// SPDX-FileCopyrightText: Copyright 2025 Vector Informatik GmbH
// SPDX-License-Identifier: MIT

#include <chrono>
#include <iostream>
#include <iomanip>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <system_error>
#include <thread>
#include <vector>
#include <cstring>

#include "common/Parsing.hpp"
#include "common/Cli.hpp"
#include "common/util/WriteUint.hpp"

#include "asio/io_context.hpp"
#include "asio/ip/tcp.hpp"

using namespace adapters;
using namespace adapters::datagram_socket;
using namespace util;

constexpr uint16_t DEFAULT_PORT = 6666;
constexpr const char* DEFAULT_ADDRESS = "0.0.0.0";
constexpr size_t HEADER_SIZE = 2;

const std::string portArg = "--port";
const std::string channelArg = "--channel";

// Keeps the lines of concurrently served channels apart.
std::mutex coutMutex;

/// A channel as the MICROSAR Adaptive IPC gateway configures it: the client's source address, optionally plus its
/// source port. The gateway listens on one TCP port and assigns each connection to a channel by its source.
struct Channel
{
    unsigned id;
    asio::ip::address address;
    std::optional<uint16_t> port;

    bool Matches(const asio::ip::tcp::endpoint& source) const
    {
        return source.address() == address && (!port || source.port() == *port);
    }

    std::string ToString() const
    {
        return "channel " + std::to_string(id) + " (" + address.to_string()
               + (port ? ":" + std::to_string(*port) : std::string{}) + ")";
    }
};

uint16_t ParsePort(const std::string& text)
{
    throwInvalidCliIf(text.empty() || text.size() > 5 || text.find_first_not_of("0123456789") != std::string::npos);
    const unsigned long port = std::stoul(text);
    throwInvalidCliIf(port == 0 || port > 65535);
    return static_cast<uint16_t>(port);
}

/// Parses "<IPv4 address>[:<port>]".
Channel ParseChannel(unsigned id, const std::string& text)
{
    Channel channel{id, {}, std::nullopt};
    const auto colon = text.find(':');
    asio::error_code ec;
    channel.address = asio::ip::make_address_v4(text.substr(0, colon), ec);
    throwInvalidCliIf(static_cast<bool>(ec));
    if (colon != std::string::npos)
        channel.port = ParsePort(text.substr(colon + 1));
    return channel;
}

uint16_t ExtractMessageSize(const uint8_t* header, Endianness endianness)
{
    if (endianness == Endianness::little_endian)
    {
        return static_cast<uint16_t>(header[0]) | (static_cast<uint16_t>(header[1]) << 8);
    }
    else
    {
        return static_cast<uint16_t>(header[1]) | (static_cast<uint16_t>(header[0]) << 8);
    }
}

std::string FormatMessage(const std::vector<uint8_t>& echoBuffer, uint16_t messageSize)
{
    std::ostringstream oss;
    // print up to 64 bytes to keep the output clean
    for (size_t i = 0; i < (HEADER_SIZE + messageSize) && i < 64; ++i)
    {
        oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(echoBuffer[i]) << " ";
    }
    if (messageSize > 64)
        oss << "...";
    return oss.str();
}

void Log(const std::string& prefix, const std::string& text)
{
    std::lock_guard<std::mutex> lock(coutMutex);
    std::cout << prefix << text << std::endl;
}

/// Echoes each framed message back to the client. `label` names the connection in the output: empty in the
/// single-client mode, "[channel N (...)] " in gateway mode.
void HandleClient(asio::ip::tcp::socket socket, Endianness endianness, const std::string& label)
{
    try
    {
        uint8_t header[HEADER_SIZE];
        std::vector<uint8_t> echoBuffer;

        while (true)
        {
            // read header
            size_t headerBytesRead = asio::read(socket, asio::buffer(header, HEADER_SIZE));
            if (headerBytesRead != HEADER_SIZE)
            {
                Log("[Error] " + label, "Invalid header size: " + std::to_string(headerBytesRead) + " bytes (expected "
                                            + std::to_string(HEADER_SIZE) + ")");
                break;
            }

            uint16_t messageSize = ExtractMessageSize(header, endianness);
            if (messageSize == 0)
            {
                Log("[Warn] " + label, "Received message with size 0");
                continue;
            }

            // resize buffer to hold header + data
            echoBuffer.resize(HEADER_SIZE + messageSize);

            std::memcpy(echoBuffer.data(), header, HEADER_SIZE);

            // read data directly into echo buffer (after header)
            size_t dataBytesRead = asio::read(socket, asio::buffer(echoBuffer.data() + HEADER_SIZE, messageSize));

            if (dataBytesRead != messageSize)
            {
                Log("[Error] " + label, "Data size mismatch! Header indicated " + std::to_string(messageSize)
                                            + " bytes, but received " + std::to_string(dataBytesRead) + " bytes");
                break;
            }

            const std::string bytes = FormatMessage(echoBuffer, messageSize);
            const std::string size = std::to_string(HEADER_SIZE + messageSize);
            Log("[Info] " + label, "Reading " + size + " bytes: " + bytes);

            // echo back
            Log("[Info] " + label, "Writing " + size + " bytes: " + bytes);

            asio::write(socket, asio::buffer(echoBuffer));
        }
    }
    catch (const std::exception& e)
    {
        Log("[Info] " + label, std::string("Connection closed: ") + e.what());
    }
}

/// Gateway mode: like the MICROSAR Adaptive IPC gateway, accept connections on one port, assign each to the
/// channel matching its source address (and port), and refuse connections that match no free channel.
/// Runs until the process is stopped. Per-connection errors are logged and skipped.
void ServeChannels(asio::ip::tcp::acceptor& acceptor, const std::vector<Channel>& channels, Endianness endianness)
{
    // static: the detached client threads below use them, so they must outlive this function
    static std::vector<bool> connected(channels.size(), false);
    static std::mutex connectedMutex;

    while (true)
    {
        asio::ip::tcp::socket socket(acceptor.get_executor());
        asio::ip::tcp::endpoint source;
        asio::error_code ec;
        acceptor.accept(socket, source, ec);
        if (ec)
        {
            Log("[Warn] ", "Accept failed: " + ec.message());
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }
        const std::string sourceText = source.address().to_string() + ":" + std::to_string(source.port());

        const Channel* channel = nullptr;
        {
            std::lock_guard<std::mutex> lock(connectedMutex);
            // channels with a source port first, so an address-only channel can't take a client that has its own
            for (const bool withPort : {true, false})
            {
                for (const auto& candidate : channels)
                {
                    if (candidate.port.has_value() == withPort && candidate.Matches(source) && !connected[candidate.id])
                    {
                        channel = &candidate;
                        connected[candidate.id] = true;
                        break;
                    }
                }
                if (channel != nullptr)
                    break;
            }
        }

        if (channel == nullptr)
        {
            Log("[Warn] ", "Refused connection from " + sourceText + ": it matches no free channel");
            asio::error_code ignored;
            socket.shutdown(asio::ip::tcp::socket::shutdown_both, ignored);
            socket.close(ignored);
            continue;
        }

        Log("[Info] ", "Client " + sourceText + " connected on " + channel->ToString());
        try
        {
            std::thread([socket = std::move(socket), channel, endianness]() mutable {
                const std::string label = "[" + channel->ToString() + "] ";
                HandleClient(std::move(socket), endianness, label);
                {
                    std::lock_guard<std::mutex> lock(connectedMutex);
                    connected[channel->id] = false;
                }
                Log("[Info] " + label, "Client disconnected");
            }).detach();
        }
        catch (const std::system_error& e)
        {
            // the socket was moved into the lambda and is closed with it; free the slot so the client can retry
            {
                std::lock_guard<std::mutex> lock(connectedMutex);
                connected[channel->id] = false;
            }
            Log("[Warn] ", "Can't serve " + channel->ToString() + ": " + e.what());
        }
    }
}

void PrintHelp(bool userRequested = false)
{
    // clang-format off
    std::cout << "Usage (defaults in curly braces if you omit the switch):" << std::endl;
    std::cout << "sil-kit-demo-veipc-echo-server [" << endiannessArg << " <big_endian|{little_endian}>]\n"
                 "                               [" << portArg << " <port{" << DEFAULT_PORT << "}>]\n"
                 "                               [[" << channelArg << " <IPv4 address>[:<port>]]]\n"
                 "\n"
                 "Without " << channelArg << ", the server echoes the data of one client and stops when it disconnects.\n"
                 "With " << channelArg << ", it acts like the MICROSAR Adaptive IPC gateway: each " << channelArg << " defines a\n"
                 "channel (ids 0, 1, ... in the given order) by the client's source address and optional source port.\n"
                 "Connections whose source matches no free channel are refused. The server runs until it is stopped.\n";
    std::cout << "\n"
        "Example:\n"
        "sil-kit-demo-veipc-echo-server " << endiannessArg << " little_endian\n"
        "\n"
        "Example of a gateway with two channels told apart by source port:\n"
        "sil-kit-demo-veipc-echo-server " << portArg << " 6789 " << channelArg << " 127.0.0.1:19000 " << channelArg << " 127.0.0.1:19001\n"
        "and the adapter's sockets bound to those source ports with @<local port>:\n"
        "sil-kit-adapter-veipc 127.0.0.1:6789@19000,toSocket,fromSocket 127.0.0.1:6789@19001,diagToSocket,diagFromSocket\n";

    if (!userRequested)
        std::cout << "\n"
            "Pass "<<helpArg<<" to get this message.\n";
    // clang-format on
};

int main(int argc, char** argv)
{
    try
    {
        if (findArg(argc, argv, "--help", argv) != nullptr)
        {
            PrintHelp(true);
            return CodeSuccess;
        }

        const std::array<const std::string*, 3> switchesWithArg = {&endiannessArg, &portArg, &channelArg};
        const std::array<const std::string*, 1> switchesWithoutArg = {&helpArg};

        throwInvalidCliIf(thereAreUnknownArguments(argc, argv, switchesWithArg, switchesWithoutArg));

        // parse endianness option
        const std::string endiannessValue = getArgDefault(argc, argv, endiannessArg, "little_endian");
        Endianness endianness = Endianness::little_endian;
        if (endiannessValue == "big_endian")
            endianness = Endianness::big_endian;
        else if (endiannessValue != "little_endian")
        {
            std::cerr << "[Error] Invalid endianness value '" << endiannessValue
                      << "'. Expected 'big_endian' or 'little_endian'." << '\n';
            throw InvalidCli();
        }

        const uint16_t port = ParsePort(getArgDefault(argc, argv, portArg, std::to_string(DEFAULT_PORT)));

        std::vector<Channel> channels;
        foreachArgDo(argc, argv, channelArg,
                     [&](char* arg) { channels.push_back(ParseChannel(static_cast<unsigned>(channels.size()), arg)); });

        std::cout << "[Info] Using " << endiannessValue << " for header size" << '\n';

        asio::io_context io;
        asio::ip::tcp::acceptor acceptor(io, {asio::ip::make_address(DEFAULT_ADDRESS), port});

        std::cout << "[Info] Server listening on " << DEFAULT_ADDRESS << ":" << port << '\n';

        if (!channels.empty())
        {
            for (const auto& channel : channels)
                std::cout << "[Info] Accepting " << channel.ToString() << '\n';
            std::cout << std::flush;
            ServeChannels(acceptor, channels, endianness);
            return CodeSuccess;
        }

        // waits for the client to connect
        asio::ip::tcp::socket socket(io);
        acceptor.accept(socket);
        std::cout << "[Info] Client connected" << '\n';

        // handle the client (blocks until client disconnects)
        HandleClient(std::move(socket), endianness, "");

        std::cout << "[Info] Client disconnected, shutting down" << '\n';
    }
    catch (const InvalidCli&)
    {
        PrintHelp();
        std::cerr << "\nInvalid command line arguments." << '\n';
        return CodeErrorCli;
    }
    catch (const std::exception& e)
    {
        std::cerr << "[Error] " << e.what() << '\n';
        return CodeErrorOther;
    }

    return CodeSuccess;
}

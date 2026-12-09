// SPDX-FileCopyrightText: Copyright 2025 Vector Informatik GmbH
// SPDX-License-Identifier: MIT

#include "SilKitAdapterVeIpc.hpp"

#include <thread>
#include <iostream>
#include <chrono>
#include <regex>

#include "asio/io_context.hpp"

#include "silkit/util/serdes/Serialization.hpp"
#include "silkit/services/pubsub/all.hpp"

#include "common/Cli.hpp"
#include "common/Parsing.hpp"
#include "common/ParticipantCreation.hpp"
#include "common/SocketToDatagramPubSubAdapter.hpp"

using namespace adapters;
using namespace datagram_socket;
using namespace util;

const std::string adapters::defaultParticipantName = "SilKitAdapterVeIpc";

void PrintVersion()
{
    std::cout << "SIL Kit Adapter veIPC - version: " << SILKIT_ADAPTER_VERSION << std::endl;
}

void print_help(bool userRequested = false)
{
    // clang-format off
    std::cout << "Usage (defaults in curly braces if you omit the switch):" << std::endl
        << "sil-kit-adapter-veipc\n"
        << help::SocketAdapterArgumentHelp("<host>:<port>[@<local port>]", "    ") << '\n'
        << "  [" << participantNameArg << " <participant's name{" << defaultParticipantName << "}>]\n"
        << "  [" << configurationArg << " <path to .silkit.yaml or .json configuration file>]\n"
        << "  [" << regUriArg << " silkit://<host{localhost}>:<port{8501}>]\n"
        << "  [" << logLevelArg << " <Trace|Debug|Warn|{Info}|Error|Critical|Off>]\n"
        << "  [" << endiannessArg << " <big_endian|{little_endian}>]\n"
        << "\nThe first positional argument is mandatory and must be of the form <host>:<port>,<toAdapterTopic>,<fromAdapterTopic>.\n"
        << "Optionally, @<local port> binds the socket to that source port before connecting.\n"
        << "SIL Kit-specific CLI arguments will be overwritten by the config file passed by "
        << configurationArg << ".\n";

    std::cout << "\nExample:\n"
        << "sil-kit-adapter-veipc localhost:6666,toSocket,fromSocket " << endiannessArg << " little_endian\n";

    std::cout << "\nExample with two sockets to one server, told apart by their local port:\n"
        << "sil-kit-adapter-veipc 127.0.0.1:6789@19000,toSocket,fromSocket 127.0.0.1:6789@19001,diagToSocket,diagFromSocket\n";

    std::cout << "\nPass "<< versionArg <<" to get the version of the Adapter.\n";

    if (!userRequested)
        std::cout << "\nPass " << helpArg << " to get this message.\n";
    // clang-format on
};

int main(int argc, char** argv)
{
    if (findArg(argc, argv, versionArg, argv) != NULL)
    {
        PrintVersion();
        return CodeSuccess;
    }

    PrintVersion();

    if (findArg(argc, argv, helpArg, argv) != NULL)
    {
        print_help(true);
        return CodeSuccess;
    }


    asio::io_context ioContext;
    try
    {
        // Parse endianness switch before creating participant (default little_endian)
        std::string endiannessStr = getArgDefault(argc, argv, endiannessArg, "little_endian");
        Endianness endianness = Endianness::little_endian;
        if (endiannessStr == "big_endian")
            endianness = Endianness::big_endian;
        else if (endiannessStr != "little_endian")
        {
            std::cerr << "Invalid endianness value '" << endiannessStr << "'. Expected 'big_endian' or 'little_endian'."
                      << std::endl;
            throw InvalidCli();
        }

        const std::array<const std::string*, 5> switchesWithArg = {&endiannessArg, &regUriArg, &logLevelArg,
                                                                   &participantNameArg, &configurationArg};
        const std::array<const std::string*, 1> switchesWithoutArg = {&helpArg};

        // Collect positional socket specifications
        auto socketSpecs = adapters::CollectPositionalSocketArgs(argc, argv, switchesWithArg, switchesWithoutArg);

        // Create SIL Kit participant and services
        SilKit::Services::Logging::ILogger* logger;
        SilKit::Services::Orchestration::ILifecycleService* lifecycleService;
        std::promise<void> runningStatePromise;
        std::string participantName = defaultParticipantName;
        static constexpr uint8_t headerSize = 2; // default typical size field length

        const auto participant =
            CreateParticipant(argc, argv, logger, &participantName, &lifecycleService, &runningStatePromise);

        // Instantiate socket adapters
        std::vector<std::unique_ptr<SocketToDatagramPubSubAdapter>> transmitters;
        std::set<std::string> alreadyProvidedSockets;
        transmitters.reserve(socketSpecs.size());
        for (auto spec : socketSpecs)
        {
            transmitters.emplace_back(
                SocketToDatagramPubSubAdapter::parseArgument(spec, alreadyProvidedSockets, participantName, ioContext,
                                                             participant.get(), endianness, headerSize, logger));
        }

        auto finalStateFuture = lifecycleService->StartLifecycle();

        std::thread ioContextThread([&ioContext]() { ioContext.run(); });

        promptForExit();

        Stop(ioContext, ioContextThread, *logger, &runningStatePromise, lifecycleService, &finalStateFuture);
    }
    catch (const SilKit::ConfigurationError& error)
    {
        std::cerr << "Invalid configuration: " << error.what() << std::endl;
        return CodeErrorConfiguration;
    }
    catch (const InvalidCli&)
    {
        print_help();
        std::cerr << std::endl << "Invalid command line arguments." << std::endl;
        return CodeErrorCli;
    }
    catch (const SilKit::SilKitError& error)
    {
        std::cerr << "SIL Kit runtime error: " << error.what() << std::endl;
        return CodeErrorOther;
    }
    catch (const std::exception& error)
    {
        std::cerr << "Something went wrong: " << error.what() << std::endl;
        return CodeErrorOther;
    }

    return CodeSuccess;
}

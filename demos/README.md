# VeIPC Echo Server Demo

The aim of this demo is to showcase how the SIL Kit Adapter veIPC can be used together with an application that acts as a mockup for the actual MICROSAR Adaptive component for veIPC communication. This mockup provides a TCP socket, the SIL Kit Adapter veIPC can connect to and it receives framed datagrams over this TCP socket connection and echoes the data back.

The communication between the SIL Kit Adapter veIPC and the mockup application happens with framed message protocol (as with the actual MICROSAR Adaptive component). Each message consists of a 2-byte length header followed by the payload data.

There is also an additional SIL Kit participant which generates random messages for this already explained setup.

The echo server listens on TCP port 6666 by default and can be configured for different endianness modes: `little_endian` and `big_endian`.

## Demo Common Steps

Before running any demo, you need to setup the SIL Kit registry:

```
/path/to/SilKit-x.y.z-$platform/SilKit/bin/sil-kit-registry --listen-uri 'silkit://0.0.0.0:8501'
```

## Basic Echo Demo

First launch the echo server, which will listen for incoming socket connections:

```
./bin/sil-kit-demo-veipc-echo-server --endianness little_endian
[Info] Using little_endian for header size
[Info] Server listening on 0.0.0.0:6666
```

> The server binds to `0.0.0.0:6666` by default. Pass `--port <port>` to listen on another port.

Then, launch the adapter in a separate terminal, which connects to the registry (to connect to other participants) and to the echo server to transmit data:

```
./bin/sil-kit-adapter-veipc localhost:6666,toSocket,fromSocket --endianness little_endian
[date time] [SilKitAdapterVeIpc] [info] Creating participant, ParticipantName: SilKitAdapterVeIpc, RegistryUri: silkit://localhost:8501, SilKitVersion: 5.0.7
[date time] [SilKitAdapterVeIpc] [info] Connected to registry at 'tcp://127.0.0.1:8501' via 'tcp://127.0.0.1:47356' (local:///tmp/SilKitRegi1c2f6436cf7eedb.silkit, tcp://localhost:8501)
[date time] [SilKitAdapterVeIpc] [info] Socket connection successfully established to localhost:6666 from local port 47358
Press CTRL + C to stop the process...
```

You should see the echo server accepting the connection:

```
[Info] Client connected
```

### Automatic Sender Demo Participant

The `sil-kit-demo-veipc-auto-sender` application is a SIL Kit participant that automatically sends random payloads through the `toSocket` topic and receives echoed data on the `fromSocket` topic. You can run it as follows:

```
   ./bin/sil-kit-demo-veipc-auto-sender --payload-size 8
   [date time] [VeIpcAutoSender] [info] Creating participant, ParticipantName: VeIpcAutoSender, RegistryUri: silkit://localhost:8501
   [date time] [VeIpcAutoSender] [info] Payload size set to 8 bytes
   [date time] [VeIpcAutoSender] [info] Starting to send random 8-byte payloads every 2 seconds...
   [date time] [VeIpcAutoSender] [info] Press CTRL + C to stop the process...
   [date time] [VeIpcAutoSender] [info] AutoSender >> Adapter: a3 7f 2c 91 45 bb 0e 12
   [date time] [VeIpcAutoSender] [info] Adapter >> AutoSender: a3 7f 2c 91 45 bb 0e 12
   [date time] [VeIpcAutoSender] [info] AutoSender >> Adapter: 5d c2 89 04 f1 3a 6e 77
   [date time] [VeIpcAutoSender] [info] Adapter >> AutoSender: 5d c2 89 04 f1 3a 6e 77
   ...
```
> The --payload-size argument is optional. When omitted, the sender will automatically generate random payloads starting at 1 byte and incrementing by 1 byte every two seconds until 10 bytes, then restarting at 1 byte.
> The topics default to `toSocket` (publish) and `fromSocket` (subscribe). Pass `--publish-topic` and `--subscribe-topic` to use others.

In the following diagram you can see the whole setup. It illustrates the data flow going through each component involved.
```
                          +------------------+--------------------------+
                          | Payload Length   |     Payload Data         |
                          |     (2 bytes)    |    (variable size)       |
                          +------------------+--------------------------+
                                                   \
                                                    \  
    +--[ VeIpcEchoServer ]--+--[Socket]--+           )            +--[ SIL Kit Adapter veIPC ]--+
    |                       |  < 6666 >  |< -------------------- >|                             |          
    +-----------------------+------------+                        +-----------------------------+       
                                                                                ^
                                                                                | _          +--------------------+
                                                                                |  \ _______ |    Payload Data    |
                                           SIL Kit topics:                      |            |   (variable size)  |
                                                                                |            +--------------------+                  
    +--[ VeIpcAutoSender ]--+               > toSocket >                        v                      
    |                       |----        ------------------       +-----[ SIL Kit Registry ]-----+                                   
    +-----------------------+    |      /                  \      |                              |                                                      
                                 |------                    ------|                              |           
    +----[ Vector CANoe ]---+    |      \                  /      |                              |
    |                       |----        ------------------       |                              |
    +-----------------------+             < fromSocket <          +------------------------------+
```

## Several Channels to One Gateway Demo

A gateway listens on one TCP port and assigns each connection to a channel by the client's source address, optionally plus its source port. The echo server can act as one: each `--channel <IPv4 address>[:<port>]` defines a channel (ids 0, 1, ... in the given order), and a connection whose source matches no free channel is refused. In this mode the server serves all channels at once and runs until it is stopped.

Launch the gateway mockup with two channels told apart by source port:

```
./bin/sil-kit-demo-veipc-echo-server --port 6789 --channel 127.0.0.1:19000 --channel 127.0.0.1:19001
[Info] Using little_endian for header size
[Info] Server listening on 0.0.0.0:6789
[Info] Accepting channel 0 (127.0.0.1:19000)
[Info] Accepting channel 1 (127.0.0.1:19001)
```

Then launch one adapter with one socket per channel, each bound to its source port with `@<local port>`:

```
./bin/sil-kit-adapter-veipc 127.0.0.1:6789@19000,toSocket,fromSocket 127.0.0.1:6789@19001,diagToSocket,diagFromSocket
```

The gateway mockup assigns both connections to their channels:

```
[Info] Client 127.0.0.1:19000 connected on channel 0 (127.0.0.1:19000)
[Info] Client 127.0.0.1:19001 connected on channel 1 (127.0.0.1:19001)
```

Finally, launch one automatic sender per channel:

```
./bin/sil-kit-demo-veipc-auto-sender --payload-size 4
./bin/sil-kit-demo-veipc-auto-sender --name DiagAutoSender --publish-topic diagToSocket --subscribe-topic diagFromSocket --payload-size 8
```

Each sender gets its own payloads back, and the gateway mockup logs which channel carried them:

```
[Info] [channel 0 (127.0.0.1:19000)] Reading 6 bytes: 04 00 9e 12 c7 55
[Info] [channel 1 (127.0.0.1:19001)] Reading 10 bytes: 08 00 3b a0 5f 11 e2 07 c4 9d
```

Without `@<local port>`, the adapter's sockets connect from random source ports, and the gateway mockup refuses them:

```
[Warn] Refused connection from 127.0.0.1:41234: it matches no free channel
```

The adapter then reports the closed connection and exits:

```
[date time] [SilKitAdapterVeIpc] [info] Socket connection successfully established to 127.0.0.1:6789 from local port 41234
[date time] [SilKitAdapterVeIpc] [error] 127.0.0.1:6789 closed the connection from local port 41234 before sending any data. If the server tells its clients apart by source port, set the expected one with 127.0.0.1:6789@<local port>. (code=2, msg=End of file)
```


## Adding CANoe (19 SP3 or newer) as a participant
Before you can connect CANoe to the SIL Kit network you should adapt the ``RegistryUri`` in ``./demos/SilKitConfig_CANoe.silkit.yaml`` to the IP address of your system where your sil-kit-registry is running.

### CANoe Desktop Edition
Load the ``veIPC_CANoe_demo.cfg`` from the ``./demos/CANoe`` directory. After starting the demo, the current payload appears in the *Data Window*. Then you can see the payload being updated in this *Data Window*, and you can send data to the socket through the *Symbol Panel*:
![CHANGE_PAYLOAD](images/updating_payload_screenshot.png)

Before doing this it makes sense to stop the *AutoSender* application first. Optionally you can also start the test unit execution of included test configuration. While the demo server is running the test should be successful. It sends some bytes through the *toSocket* topic, then receives them on the *fromSocket* one.

### CANoe4SW Server Edition (Windows)
You can also run the same test set with CANoe4SW SE by executing the following PowerShell script ./demos/CANoe4SW_SE/run.ps1. The test cases are executed automatically and you should see a short test report in PowerShell after execution.

### CANoe4SW Server Edition (Linux)
You can also run the same test set with CANoe4SW SE 19 SP3 or newer (Linux). In demos/CANoe4SW_SE/run.sh you should adapt `default_canoe4sw_se_install_dir` to the path of your CANoe4SW SE installation. Afterwards, you can execute demos/CANoe4SW_SE/run.sh. The CANoe4SW SE environment is created and test cases are executed automatically. You should see a short test report in your terminal after execution.

**Note:** CANoe4SW SE environment creation is only possible in Linux since CANoe4SW SE 19 SP3. If you are using an older version, first run the demos/CANoe4SW_SE/createEnvForLinux.ps1 Powershell script on your Windows system using the CANoe4SW SE (Windows) tools to set up the Linux test environment. Then, copy the `Default.venvironment` and `testEchoServer.vtestunit` folders into the demos/CANoe4SW_SE directory on your Linux system. After that, you can execute the demos/CANoe4SW_SE/run.sh script. 

## Using the SIL Kit Dashboard

For general instructions and features, see the documentation in [common/demos/README.md](https://github.com/vectorgrp/sil-kit-adapters-common/blob/main/docs/sil-kit-dashboard/README.md).

### Steps for the Demo

1. Start the SIL Kit registry with dashboard support:
    ```
    /path/to/SilKit-x.y.z-$platform/SilKit/bin/sil-kit-registry --listen-uri 'silkit://0.0.0.0:8501' --dashboard-uri http://localhost:8082
    ```

2. Launch the veIPC adapter and demo participants as described above.

    > With SIL Kit Dashboard version 1.1.0 or newer, you can configure the participant configuration file to enable all available metrics. See the [SIL Kit documentation](https://github.com/vectorgrp/sil-kit/blob/main/docs/troubleshooting/advanced.rst) for details.

3. Open your web browser and navigate to [http://localhost:8080/dashboard](http://localhost:8080/dashboard).

4. In the dashboard, select the registry URI (e.g., `silkit://localhost:8501`).

5. In the participant tab, you should see `SilKitAdapterVeIpc`, `VeIpcAutoSender`, and any other participants (such as CANoe).

6. Click on `SilKitAdapterVeIpc` and look under `Data / RPC Services` to find the Data Publisher/Subscriber with the topic names `fromSocket` and `toSocket` and their labels.

7. Use the dashboard to monitor participant status and troubleshoot issues specific to the demo.

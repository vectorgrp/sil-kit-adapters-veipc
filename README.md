# SIL Kit Adapter veIPC
[![Vector Informatik](https://img.shields.io/badge/Vector%20Informatik-rgb(180,0,50))](https://www.vector.com/int/en/)
[![SocialNetwork](https://img.shields.io/badge/vectorgrp%20LinkedIn®-rgb(0,113,176))](https://www.linkedin.com/company/vectorgrp/)\
[![ReleaseBadge](https://img.shields.io/github/v/release/vectorgrp/sil-kit-adapters-veipc.svg)](https://github.com/vectorgrp/sil-kit-adapters-veipc/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](https://github.com/vectorgrp/sil-kit-adapters-qemu/blob/main/LICENSE)
[![Release](https://github.com/vectorgrp/sil-kit-adapters-veipc/actions/workflows/release.yaml/badge.svg)](https://github.com/vectorgrp/sil-kit-adapters-veipc/actions/workflows/release.yaml)
[![SIL Kit](https://img.shields.io/badge/SIL%20Kit-353b42?logo=github&logoColor=969da4)](https://github.com/vectorgrp/sil-kit)

This collection of software is provided to illustrate how the [SIL Kit](https://github.com/vectorgrp/sil-kit/) can be attached to a socket provided by the Vector MICROSAR Adaptive veIPC (Vector Module for Interprocessor Communication) component. This particular socket feature is available with Vector MICROSAR Adaptive version r12.25.40 and newer. For more information regarding this component in general please refer to [MICROSAR Adaptive Product Information](https://www.vector.com/en/product/microsar-adaptive/) and the chapters regarding ``COM / External Communication (Ext.Com)`` inside the documents which can be found there.

 
The main contents are working examples of necessary software to connect the running system to a SIL Kit environment, as well as complementary demo (only a mockup of the veIPC component) application for some communication to happen. The setup showcased is based on message oriented communication via SIL Kit Publish and Subscribe topics.

This repository contains instructions to create, set up, and launch such a minimal setup.

# Getting Started
Those instructions assume you use WSL (Ubuntu) or a Linux OS for building and running the adapter (nevertheless it is also possible to do this directly on a Windows system), and use ``bash`` as your interactive shell.

## a) Getting Started with self-built Adapter and Demos
This section specifies steps you should do if you have just cloned the repository.

Before any of those topics, please change your current directory to the top-level in the ``sil-kit-adapters-veipc`` repository:

    cd /path/to/sil-kit-adapters-veipc

### Fetch Third Party Software
The first thing that you should do is initializing the submodules to fetch the required third party softwares:

    git submodule update --init --recursive

### Build the Adapter and Demos
To build the adapter, you will need a SIL Kit package ``SilKit-x.y.z-$platform`` for your platform. You can download it directly from [SIL Kit Releases](https://github.com/vectorgrp/sil-kit/releases).
The easiest way would be to download it with your web browser, unzip it and place it on your Windows file system, where it also can be accessed by WSL.

The adapter is built using ``cmake``:

    cmake --preset linux-release -DSILKIT_PACKAGE_DIR=/path/to/SilKit-x.y.z-$platform/ 
    cmake --build --preset linux-release --parallel
    

> If you have a self-built or pre-built version of SIL Kit, you can build the adapter against it by setting SILKIT_PACKAGE_DIR to the path, where the bin, include and lib directories are.

> If you have SIL Kit installed on your system, you can build the adapter against it by not providing SILKIT_PACKAGE_DIR to the installation path at all. Hint: Be aware, if you are using WSL2 this may result in issue where your Windows installation of SIL Kit is found. To avoid this specify SILKIT_PACKAGE_DIR.

> If you don't provide a specific path for SILKIT_PACKAGE_DIR and there is no SIL Kit installation on your system, a SIL Kit release package (the default version listed in common/cmake/FindSilKit.cmake) will be fetched from github.com and the adapter will be built against it.

> The Adapter can be cross-compiled to be used in QNX environments. In order to acheive that, you can cross-build the adapter for QNX systems using the provided CMake toolchain files inside the common/cmake folder.

The adapter and demo applications will be available in the ``bin`` directory as well as the ``SilKit.dll`` if you are on Windows. Additionally the ``SilKit.lib`` on Windows and the ``libSilKit.so`` on Linux are automatically copied to the ``lib`` directory.

## b) Getting Started with pre-built Adapter and Demos
Download a preview or release of the adapter directly from [SIL Kit Adapter veIPC Releases](https://github.com/vectorgrp/sil-kit-adapters-veipc/releases).

If not already existent on your system you should also download a SIL Kit Release directly from [SIL Kit Releases](https://github.com/vectorgrp/sil-kit/releases). You will need this for being able to start a sil-kit-registry.

## Install the sil-kit-adapter-veipc (optional)

### Linux installation with Debian package
On Debian systems, the most straightforward way to install the sil-kit-adapter-veipc is to use the Debian package `sil-kit-adapter-veipc_*.deb` which is provided with each release.
After downloading it, you can install it using the following command:
```
sudo apt install ./sil-kit-adapter-veipc_*.deb
```
To get more information about this Debian package you can refer to the SIL Kit Adapter Packaging [README](https://github.com/vectorgrp/sil-kit-adapters-pkg).

**Note 1:** To be able to install and run the adapter, you will also need to install the SIL Kit library. This can be done by installing the `libsilkit<major>_*.deb` package provided in the SIL Kit releases, where `<major>` corresponds to the SIL Kit major version (e.g., 5).

**Note 2:** After installing the adapter on Linux, you can run the ``sil-kit-adapter-veipc`` from any location without specifying a path. The default installation path is ``/usr/bin``.

### Linux installation with CMake
To install the sil-kit-adapter-veipc using CMake on Linux, run the following command (can be done for self-built and pre-built package after cmake configure):

    sudo cmake --build build --target install

**Note 1:** Be aware that SIL Kit itself also needs to be installed to run the adapter.

**Note 2:** After installing the adapter on Linux, you can run the ``sil-kit-adapter-veipc`` from any location without specifying a path. The default installation path is ``/usr/local/bin``.

### Windows installation
To install the sil-kit-adapter-veipc on Windows, run the following command (can be done for self-built and pre-built package after cmake configure):

    cmake --build build --target install --config Release

**Note 1:** Be aware that SIL Kit itself also needs to be installed to run the adapter.

**Note 2:** Elevated rights are needed to install the adapter under its default location. This can be achieved by running the command in a PowerShell opened as administrator.

**Note 3:** The default installation path will be ``C:\Program Files\SIL Kit Adapter veIPC <VEIPC_ADAPTER_VERSION>``, with <VEIPC_ADAPTER_VERSION> as the version of the veIPC adapter you install. 
Depending on your system this default path can be ``Program Files (x86)``.

# Run the sil-kit-adapter-veipc
This application allows the user to establish a datagram-based connection with a socket in order to bridge it to the SIL Kit:

All data received from the socket will be sent to the publish topic specified to sil-kit-adapter-veipc.
All data received on the subscribed topic specified to sil-kit-adapter-veipc will be sent to the socket.

Before you start the adapter there always needs to be a sil-kit-registry running already. Start it e.g. like this:

    /path/to/SilKit-x.y.z-$platform/SilKit/bin/sil-kit-registry --listen-uri 'silkit://0.0.0.0:8501'

The application takes the following command line arguments (defaults in curly braces if you omit the switch):
```
sil-kit-adapter-veipc
     <host>:<port>[@<local port>],
    [<namespace>::]<toAdapter topic name>[~<subscriber's name>]
       [[,<label key>:<optional label value>
        |,<label key>=<mandatory label value>
       ]],
    [<namespace>::]<fromAdapter topic name>[~<publisher's name>]
       [[,<label key>:<optional label value>
        |,<label key>=<mandatory label value>
       ]]
  [--name <participant's name{SilKitAdapterVeIpc}>]
  [--configuration <path to .silkit.yaml or .json configuration file>]
  [--registry-uri silkit://<host{localhost}>:<port{8501}>]
  [--log <Trace|Debug|Warn|{Info}|Error|Critical|Off>]
  [--endianness <big_endian|{little_endian}>]
  [--version]
  [--help]
```
There needs to be at least one ``<host>:<port>,<toAdapterTopic>,<fromAdapterTopic>`` argument, and each socket needs to be unique.

SIL Kit-specific CLI arguments will be overwritten by the config file passed by ``--configuration``.

> **Example:**
Here is an example that runs the veIPC Adapter and demonstrates the basic form of parameters that the adapter takes into account: 
> 
>     sil-kit-adapter-veipc localhost:81,toVeIpc,fromVeIpc --name SilKitAdapterVeIpc_test 
>
> In this example, the adapter has `SilKitAdapterVeIpc_test` as participant name, and uses the default values for SIL Kit URI connection (`silkit://localhost:8501`). `localhost` and port `81` are used to establish a socket connection to a source of bidirectional data. When the socket is emitting data, the adapter will send them to the topic named `fromVeIpc`, and when data arrive on the `toVeIpc` topic, they are sent through the socket.

### Several channels to one server (local port)

By default, each socket connects from a source port chosen by the operating system. Some servers, such as a MICROSAR Adaptive IPC gateway serving several channels on one TCP port, tell their clients apart by source port. For these, append `@<local port>` to the socket to bind it to that source port before connecting, e.g. `@19000`.

> **Example:** two channels to one gateway listening on `127.0.0.1:6789`, configured to map source port `19000` to its data channel and `19001` to its diagnostics channel:
>
>     sil-kit-adapter-veipc 127.0.0.1:6789@19000,toSocket,fromSocket 127.0.0.1:6789@19001,diagToSocket,diagFromSocket

Without `@<local port>`, the socket connects as before. Pick fixed ports outside the operating system's range for automatically assigned ports. Each local port can be used by one socket only. If the local port can't be bound (e.g. it is already in use), the adapter exits with an error naming it.


## Datagram framing and endianness 

The following scheme gives an overview of the data flow between the peer application's socket, the SIL Kit Adapter veIPC and CANoe.

                        +------------------+--------------------------+
                        | Payload Length   |     Payload Data         |
                        |     (2 bytes)    |    (variable size)       |
                        +------------------+--------------------------+
                                              \
                                               \  
            +---------------------+--------+    )   +---------------+       
            |  Peer Application   | Socket |< ---- >|   SKA veIPC   |       
            +---------------------+--------+        +---------------+       
                                                            ^
                                                            | _                  +--------------------+
                                                            |   \ _____________  |    Payload Data    |
                                                            v                    |   (variable size)  |
                                                    +-----------+                +--------------------+
                                                    |   CANoe   |             
                                                    +-----------+ 

Flow:
- Peer application sends framed datagrams: 2‑byte length header + payload.
- Adapter decodes length (respecting `--endianness`), publishes payload to SIL Kit topic.
- Incoming SIL Kit data is re-framed into (length header + payload) and written back to the socket.
- CANoe (or any SIL Kit participant) consumes/produces payloads without needing to handle the length header.

The adapter treats each datagram as a framed payload with a size field at the beginning. The `--endianness` argument controls how multi-byte numeric fields are interpreted when converting between the raw socket data and SIL Kit payloads.

**Important:** Choose `--endianness` to match what the peer application (the process on the other end of the socket) expects for the length header. If they differ, the peer will misinterpret frame sizes and behavior becomes undefined (truncated, merged, or discarded PDUs).

## veIPC Echo Server Demo
The aim of this demo is to showcase how the SIL Kit Adapter veIPC can be used together with an application that acts as a mockup for the actual MICROSAR Adaptive component for veIPC communication. This mockup provides a TCP socket, the SIL Kit Adapter veIPC can connect to and it receives framed datagrams over this TCP socket connection and echoes the data back.

This demo is further explained in [demos/README.md](demos/README.md).

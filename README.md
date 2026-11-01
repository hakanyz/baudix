<div align="center">
  <img src="resources/baudix_icon.svg" width="120" height="120" alt="Baudix Logo">
  <h1>Baudix</h1>
  <p><b>A Modern, Developer-Friendly Serial Terminal for Embedded Systems</b></p>
  
  [![C++ Standard](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://isocpp.org/)
  [![Framework](https://img.shields.io/badge/Qt-6.5+-41CD52.svg)](https://www.qt.io/)
  [![License](https://img.shields.io/badge/License-LGPLv3-green.svg)](LICENSE)
</div>

<br>

## Overview

Baudix is a modern Serial Port Terminal built with C++17 and Qt 6. It was developed to provide a clean, responsive, and developer-friendly environment for working with serial communications, debugging microcontrollers, and analyzing raw UART streams.

## Key Features

- **High-Performance IO:** Asynchronous serial port handling designed to process continuous data streams without freezing the user interface.
- **Dual Port Mode:** Connect and monitor two independent serial ports side by side within a single window.
- **Auto Action (Trigger & Response):** Automatically respond to incoming ASCII/HEX patterns (with configurable delay and line-endings) or trigger system actions such as starting/stopping log recording and clearing the terminal.
- **Macro System & Payloads:** Store and dispatch frequently used payloads (e.g., Bootloader triggers, firmware version requests) with a single click.
- **Logging & Snapshots:** Real-time stream recording with automatic timestamped log files, session pausing, and instant terminal exports for post-analysis debugging.
- **Hex/ASCII Parsing:** Real-time data conversion, packet detail inspection, and custom RX/TX badges to visually distinguish incoming and outgoing streams.
- **Dark Theme Ergonomics:** A custom UI built with Qt Stylesheets (QSS) for a comfortable dark mode experience during long debugging sessions.
- **In-App Updater:** An automated update system that queries GitHub Releases and performs silent background installations.
- **System Tray Integration:** Run the application silently in the background without cluttering the taskbar.

## Screenshots

<div align="center">
  <img src="docs/baudix_v1.3.8_ui_single.png" alt="Baudix Single Port Mode"><br>
  <img src="docs/baudix_v1.3.8_ui_double.png" alt="Baudix Dual Port Mode">
</div>

## Tech Stack & Architecture

- **Core Language:** C++17
- **Framework:** Qt 6 (Core, Gui, Widgets, Network, SerialPort)
- **Build System:** CMake
- **CI/CD:** GitHub Actions
- **Installer:** Inno Setup (Windows)

The core architecture relies on Qt's signal-slot mechanism to keep the main thread responsive while the `SerialPortController` handles I/O operations asynchronously. The update mechanism uses `QNetworkAccessManager` for secure API queries and binary processing.

## Build Instructions

### Prerequisites
- Qt 6.5+ (Requires SerialPort and Network modules)
- CMake 3.16+
- A C++17 compatible compiler (MSVC 2019+, GCC, or Clang)

### Compilation Steps

1. Clone the repository:
   ```bash
   git clone https://github.com/hakanyz/baudix.git
   cd baudix
   ```
2. Generate build files and compile:
   ```bash
   mkdir build && cd build
   cmake -DCMAKE_BUILD_TYPE=Release ..
   cmake --build . --config Release
   ```
3. The executable will be generated in the `build/` (or `build/Release/`) directory.

## Linux Installation & USB Port Permissions

### 1. Installing the `.deb` package
Baudix distributes a standalone `.deb` package with bundled runtime libraries for seamless compatibility across **Debian 12+**, **Ubuntu 22.04+**, and newer distributions without external Qt dependency conflicts:

```bash
sudo apt install ./baudix-*.deb
```
This automatically installs the binary to `/opt/baudix`, links it to `/usr/bin/baudix`, and configures the desktop launcher and application icons.

### 2. USB / Serial Port Permissions
During package installation, Baudix automatically installs udev rules (`99-baudix-udev.rules`) granting standard users read/write permissions to serial devices (`/dev/ttyUSB*`, `/dev/ttyACM*`).

If your device is still not accessible after hot-plugging, ensure your user is a member of the `dialout` group:
```bash
sudo usermod -aG dialout $USER
```
> **Note:** Log out and log back in (or restart) for group permission changes to take effect.

## Contributing

Contributions are welcome. Please ensure that UI modifications adhere to the established Baudix Dark Theme guidelines.

## License

This project is licensed under the GNU Lesser General Public License v3.0 (LGPLv3) - Copyright (c) 2026 Hakan (hakanyz). See the LICENSE file for details.

Baudix is also built on the [Qt](https://www.qt.io/) framework (Core, Gui, Widgets, Network, SerialPort modules), itself licensed under LGPLv3 and used here via dynamic linking.

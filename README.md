# STM32N6570-DK Firmware for BrightSense Cameras


## Introduction

This package provides a STM32N6570-DK firmware project with example applications demonstrating real-time video streaming for ST BrightSense cameras.

This project relies on STM32N6 HAL V1.3.0.


## Package Layout

This release package is a self-contained STM32CubeIDE project. Its content is
listed below.

Note that CMake support is also available for this project but it requires a Git checkout of the repository (https://github.com/STMicroelectronics/brightsense-stm32n6dk-fmw).

```text
├── app/
│   ├── stream_anycam/              Auto-detect the connected sensor and stream it (no ISP)
│   ├── stream_anycam_isp/          Auto-detect the connected sensor and stream it with N6 ISP
│   ├── stream_vd56g3/              Basic vd56g3 streaming application (no ISP)
│   ├── stream_vd56g3_isp/          vd56g3 streaming with N6 ISP (Auto-Exposure, Auto-White-Balance)
│   ├── stream_vd56g3_ll/           vd56g3 streaming using low-level sensor API
│   ├── stream_vd56g3_of/           vd56g3 Optical-Flow demo (display with N6 ISP + Optical-Flow overlay)
│   ├── stream_vd56g3_of_simple/    Simplified vd56g3 Optical-Flow demo (no ISP)
│   ├── stream_vd1943/              Basic vd1943 global-shutter streaming application (no ISP)
│   ├── stream_vd1943_isp/          vd1943 streaming with ISP processing (Auto-Exposure, Auto-White-Balance)
│   ├── stream_vd1943_ll/           vd1943 streaming using low-level sensor API
│   ├── stream_vd1943_ll_multi/     vd1943 multi-stream (RGB + IR) using low-level sensor API
│   ├── stream_vd55g1/              Basic vd55g1 streaming application (no ISP)
│   ├── stream_vd55g1_isp/          vd65g4 (VD55G1-family Bayer) streaming with N6 ISP
│   └── utils/                      Shared application utilities
├── cmake/                          CMake build scripts (toolchain, platform, configuration)
├── drivers/
│   ├── img-sensor/                 Hardware-agnostic image sensor API (high-level + low-level)
│   ├── vd56g3/                     VD56G3 family sensor driver
│   ├── vd1943/                     VD1943 family sensor driver
│   └── vd55g1/                     VD55G1 family sensor driver
├── interface/
│   ├── device/                     Sensor interface implementation (I2C read/write, GPIO, ...)
│   ├── platform/                   Platform utilities (bus management, event handling, ...)
│   └── usb/                        USB device glue (CDC-ACM) for the USB device middleware
├── lib/
│   ├── stm32-aps256/               APS256XX external PSRAM support
│   ├── stm32-mw-isp/               ISP middleware (AE/AWB algorithms, sensor tuning files)
│   └── stm32-mw-usb-device/        USB device middleware
├── platform/
│   ├── Drivers/                    CMSIS + STM32N6xx HAL drivers
│   └── FSBL/                       First Stage Boot Loader
│       ├── Core/                   Peripheral and system initialization (CubeMX-generated)
│       ├── .project / .cproject    STM32CubeIDE project files
│       └── STM32N657X0HXQ.ld       Linker script
├── CHANGELOG.md                    Release notes
├── CMakeLists.txt                  CMake build entry point
├── README.md                       This file
└── LICENSE.md                      License terms
```


## Applications

| Application | Description |
|-------------|-------------|
| `stream_anycam` | Sensor-agnostic streaming. Auto-detects which supported sensor answers on the bus, then streams it at the largest resolution that is a multiple of the screen size. No ISP. |
| `stream_anycam_isp` | Sensor-agnostic streaming with ISP processing. Auto-detects the connected sensor, applies the matching IQ tuning (per sensor family and mono/colour variant), then streams an enhanced image (thanks to ISP 2A algos). |
| `stream_vd56g3` | Basic VD56G3 camera streaming. RGB capture pipeline: VD56G3 → DCMIPP → display. Uses high-level `img_sensor` API. No ISP. Baseline for camera bring-up. |
| `stream_vd56g3_isp` | Streaming with ISP processing. Adds Auto-Exposure, Auto-White-Balance, and IQ tuning via the ISP middleware. |
| `stream_vd56g3_ll` | Streaming using low-level sensor API (`ll_img_sensor`). Fine-grained control: stream selection, pixel depth, data type, register-level exposure. |
| `stream_vd56g3_of` | Streaming with ISP + Optical-Flow overlay. Combines RGB stream with VD56G3 OF descriptors and renders motion vectors on display. |
| `stream_vd56g3_of_simple` | Simplified Optical-Flow demo. Lightweight OF capture with basic markers overlay. No ISP. For fast prototyping of motion detection. |
| `stream_vd1943` | Basic VD1943 global-shutter camera streaming. Capture pipeline: VD1943 → DCMIPP → display. Uses high-level `img_sensor` API. No ISP. This is the baseline bring-up application. |
| `stream_vd1943_isp` | VD1943 streaming with ISP processing. Adds demosaicing, Auto-Exposure, Auto-White-Balance, and IQ tuning through the ISP middleware. |
| `stream_vd1943_ll` | VD1943 streaming using the low-level sensor API (`ll_img_sensor`). Provides fine-grained control over stream selection, pixel depth, data type, and register-level exposure settings. |
| `stream_vd1943_ll_multi` | VD1943 multi-context streaming with the low-level sensor API. Demonstrates concurrent RGB+IR streams (making use of multi-context). Stream 1: Global Shutter / IR / RAW8 and Stream 2: Global Shutter / RGB / RAW10, image being routed and enhanced through ISP processing. |
| `stream_vd55g1` | Basic VD55G1 camera streaming. Capture pipeline: VD55G1 → DCMIPP → display. Uses high-level `img_sensor` API. Single MIPI CSI-2 data lane. No ISP. Baseline for camera bring-up. |
| `stream_vd55g1_isp` | VD55G1-family streaming with ISP processing. Adds demosaicing, Auto-Exposure, Auto-White-Balance, and IQ tuning through the ISP middleware. Currently only targets the Bayer RGB variant (VD65G4). |


## Get the sources

The drivers and libraries are Git submodules. Clone the repository with its submodules:

```bash
git clone --recurse-submodules https://github.com/STMicroelectronics/brightsense-stm32n6dk-fmw.git
```

or run `git submodule update --init` in an existing clone.


## STM32N6570-DK Boot Modes

On the STM32N6570-DK, the boot mode is selected with the on-board BOOT0 and BOOT1 switches:

| Boot mode       | BOOT0 | BOOT1 | Description                                         |
| --------------- | :---: | :---: | --------------------------------------------------- |
| Debug           |   L   |   H   | Development boot, firmware loaded from RAM          |
| Boot from flash |   L   |   L   | Application loaded from the external flash on reset |


## Quickstart with STM32CubeIDE

Tested with STM32CubeIDE v2.1.1

### Open STM32CubeIDE and import the project

1. Launch STM32CubeIDE and import the project available within the `platform` folder.

    *File -> Import -> Existing Projects into Workspace -> Select root directory -> Browse -> `platform` -> Finish*

2. Only the `FSBL` project is necessary (other projects can be unchecked during import).


### Select active build configuration and build project

1. Choose the active build configuration from the menu.

    *Project -> Build Configurations -> Set Active -> `<Configurations>`*

2. Build the project with selected build configuration.

    *Project -> Build Project*

### Run / Debug from RAM

Set BOOT1 to H to load the firmware from RAM (see [Boot Modes](#stm32n6570-dk-boot-modes)), then:

1. Run the firmware without debug mode.

    *Run -> Run Configurations*

    **OR**

2. Debug the firmware.

    *Run -> Debug Configurations*

### Sign the application for boot from flash

To boot from external flash, sign the application binary with the STM32 signing tool. Run the command from the STM32CubeProgrammer installation folder:

```
./STM32_SigningTool_CLI.exe -bin "<your_app>.bin" -nk -t fsbl -hv 2.3 -o "<your_app>_signed.bin"
```


## Quickstart with CMake

When cloned from GitHub (https://github.com/STMicroelectronics/brightsense-stm32n6dk-fmw), this project can also be built with the CMake build system.

[STM32CubeCLT](https://www.st.com/en/development-tools/stm32cubeclt.html) provides the tools required to build the project:

- CMake 3.27 or newer.
- Ninja.
- GNU Tools for STM32 (including `arm-none-eabi-gcc` and binutils).
- STM32CubeProgrammer (including the STM32 signing tool)

Ensure that the required tools are installed and available in your `PATH`.

Configure and build all applications:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-none-eabi.cmake
cmake --build build
```

To build a single application, for example `stream_anycam`, run `cmake --build build --target stream_anycam`.

The outputs are written to `build/bin`: `<application>.elf` (run or debug from RAM), `<application>.bin`, `<application>.hex` and `<application>_signed.bin` (signed for boot from flash).


## Boot from Flash

If one wants to have a persistent application, it's necessary to boot from the external flash rather than running from RAM.

The STM32N6 has no internal flash: on reset the boot ROM loads the signed FSBL image from the external flash at `0x70000000`.

Use STM32CubeProgrammer to flash the signed binary produced by either quickstart. The commands below use Windows executable names and are run from the STM32CubeProgrammer installation folder.

1. Set BOOT1 to H.

2. Flash the signed binary file to the external flash:
    ```
    ./STM32_Programmer_CLI.exe -c port=SWD mode=HOTPLUG ap=1 -el ./ExternalLoader/MX66UW1G45G_STM32N6570-DK.stldr -hardRst -w "<your_app>_signed.bin" 0x70000000
    ```

3. Set BOOT1 to L and press the reset button to boot the application from the external flash memory.

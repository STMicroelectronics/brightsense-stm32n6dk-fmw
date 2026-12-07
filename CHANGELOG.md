# Changelog


## [2.1.0] - 2026-12-03

### Added
- VD55G1 sensor family support (VD55G1, VD55G4 and VD65G4) through the VD55G1
  driver submodule, with the `stream_vd55g1` and `stream_vd55g1_isp`
  applications.
- Sensor-agnostic `stream_anycam` and `stream_anycam_isp` applications that
  auto-detect the connected sensor.
- USB device support (CDC-ACM glue in `interface/usb`) based on the STM32 USB
  device middleware.
- APS256XX external PSRAM support.
- STM32N6 FSBL firmware signing and external memory bring-up.

### Changed
- STM32N6 HAL updated to V1.3.0 (platform configuration regenerated).
- STM32 ISP library updated to v2.1.0, with the ST Imaging tuning files.
- Submodules updated to the image sensor API 1.2.0, the VD56G3 driver 2.1.0,
  the VD1943 driver 2.1.0 and the VD55G1 driver 2.0.0.
- Improved `arm-none-eabi-gcc` discovery in the CMake toolchain.
- Harmonized ISP application naming and helper usage.

### Fixed
- Signing tool stall: the previous signed output is removed before signing.
- Random DCMIPP pipe1 overrun (`PIPE1_OVR`) stopping the streaming
  applications with the frame buffers in external PSRAM.
- External PSRAM refresh and initialization prescaler, which were not applied.


## [2.0.0] - 2026-06-15

VD1943 camera support.

### Added
- VD1943 camera driver submodule and streaming applications: `stream_vd1943`,
  `stream_vd1943_ll`, `stream_vd1943_isp` and `stream_vd1943_ll_multi`
  (multi-stream).
- STM32CubeIDE build configurations for the VD1943 applications.
- Multi-pipe and multi-screen support in the application utilities.
- Pixel pattern conversion for ISP demosaicing.

### Changed
- Submodules updated to the image sensor API 1.1.0, the VD56G3 driver 2.0.1 and
  the VD1943 driver 2.0.0.


## [1.0.0] - 2026-04-01

Initial release of the STM32N6570-DK firmware for BrightSense cameras.

### Added
- STM32CubeIDE project and CMake build for the STM32N6570-DK board.
- VD56G3 camera driver and image sensor API (`img_sensor.h`) submodules.
- STM32 ISP library integration (Auto-Exposure, Auto-White-Balance, IQ
  tuning).
- VD56G3 application examples, with and without Optical Flow:
  `stream_vd56g3`, `stream_vd56g3_ll`, `stream_vd56g3_isp`, `stream_vd56g3_of`
  and `stream_vd56g3_of_simple`.

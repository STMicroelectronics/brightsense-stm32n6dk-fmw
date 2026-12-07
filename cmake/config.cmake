# path configuration
set(APP_PATH ${PROJECT_SOURCE_DIR}/app CACHE PATH "applicative use-cases location")
set(DRIVER_PATH ${PROJECT_SOURCE_DIR}/drivers/ CACHE PATH "driver location")
set(LIB_PATH ${PROJECT_SOURCE_DIR}/lib CACHE PATH "libraries location")
set(PLATFORM_PATH ${PROJECT_SOURCE_DIR}/platform CACHE PATH "platform location")
set(INTERFACE_PATH ${PROJECT_SOURCE_DIR}/interface CACHE PATH "interface location")

# build config
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin CACHE PATH "bin output directory")
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# firmware signing (STM32N6 FSBL)
if(CMAKE_HOST_WIN32)
    set(_signing_tool_exe STM32_SigningTool_CLI.exe)
else()
    set(_signing_tool_exe STM32_SigningTool_CLI)
endif()
# Signing tool looked up in the PATH. Set STM32_SIGNING_TOOL to use another one. Without it, the
# *_signed.bin images are not produced.
find_program(STM32_SIGNING_TOOL ${_signing_tool_exe}
    DOC "STM32 signing tool used to produce *_signed.bin images")
if(STM32_SIGNING_TOOL)
    message(STATUS "STM32 signing tool: ${STM32_SIGNING_TOOL}")
else()
    message(WARNING "${_signing_tool_exe} not found: the *_signed.bin images are not produced "
                    "(add the STM32CubeProgrammer bin folder to the PATH or set STM32_SIGNING_TOOL)")
endif()
set(STM32_SIGNING_HW_VERSION 2.3 CACHE STRING "Hardware version passed to the signing tool (-hv)")

# Detect the signing tool version and whether it needs the legacy "--align"
# option. Recent tools (>= v2.17) pad the image automatically and REJECT
# "--align"; older tools require it to align the signed image. We probe the
# tool once at configure time and keep the result in the cache.
if(NOT DEFINED STM32_SIGNING_ALIGN_FLAG)
    set(STM32_SIGNING_ALIGN_FLAG "" CACHE INTERNAL "Extra signing option for image alignment")
    if(EXISTS ${STM32_SIGNING_TOOL})
        # Read the reported version (format: "Version: v2.20.0").
        execute_process(
            COMMAND ${STM32_SIGNING_TOOL} --version
            OUTPUT_VARIABLE _signing_version_out
            ERROR_VARIABLE _signing_version_out
            OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(_signing_version_out MATCHES "[vV]([0-9]+)\\.([0-9]+)\\.([0-9]+)")
            set(_signing_version "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")
        else()
            set(_signing_version "unknown")
        endif()

        # Authoritative test: does this version actually know "--align"?
        execute_process(
            COMMAND ${STM32_SIGNING_TOOL} --help
            OUTPUT_VARIABLE _signing_help_out
            ERROR_VARIABLE _signing_help_out)
        if(_signing_help_out MATCHES "--align")
            set(STM32_SIGNING_ALIGN_FLAG "--align" CACHE INTERNAL "Extra signing option for image alignment")
            message(STATUS "STM32 signing tool ${_signing_version}: using legacy '--align' option")
        else()
            message(STATUS "STM32 signing tool ${_signing_version}: '--align' not needed (auto-padding)")
        endif()
    endif()
endif()





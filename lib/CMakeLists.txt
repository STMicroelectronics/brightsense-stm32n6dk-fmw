
message(STATUS "Lib : ")

message(STATUS " - aps256xx (PSRAM driver) ")
# AP Memory APS256XX PSRAM component (public ST submodule lib/stm32-aps256).
# The driver only depends on the STM32 HAL XSPI API (via platform_driver) and on
# application-provided aps256xx_conf.h supplied by the consumer (kept in
# interface/platform) to leave the submodule pristine.
#
# STATIC (not OBJECT) so the dependency propagates transitively: apps only need
# to link interface_platform (which links aps256xx PUBLIC) and the archive is
# pulled in automatically. OBJECT library object files do NOT propagate through
# an intermediate OBJECT library to the final executable.
add_library(aps256xx STATIC ${LIB_PATH}/stm32-aps256/aps256xx.c)
target_include_directories(aps256xx
    PUBLIC
        ${LIB_PATH}/stm32-aps256
        ${INTERFACE_PATH}/platform   # application-provided aps256xx_conf.h
)
target_link_libraries(aps256xx PUBLIC platform)

message(STATUS " - stm32-mw-isp ")
# stm32_mw_isp requires an app-specific isp_conf.h at compile time.
# It cannot be a single shared OBJECT library.
# Call stm32_mw_isp_create() from each app's CMakeLists.txt to build a
# per-app instance compiled with the app's own isp_conf.h.
#
# Usage:  stm32_mw_isp_create(<target_name> <isp_conf_dir>)
#   target_name  : unique CMake target name  (e.g. stm32_mw_isp_myapp)
#   isp_conf_dir : directory that contains the app's isp_conf.h
function(stm32_mw_isp_create target_name isp_conf_dir)
    set(_path ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/stm32-mw-isp)
    add_library(${target_name} OBJECT
        ${_path}/isp/Src/isp_ae_algo.c
        ${_path}/isp/Src/isp_algo.c
        ${_path}/isp/Src/isp_awb_algo.c
        ${_path}/isp/Src/isp_cmd_parser.c
        #${_path}/isp/Src/isp_conf_template.c
        ${_path}/isp/Src/isp_core.c
        ${_path}/isp/Src/isp_services.c
        ${_path}/isp/Src/isp_tool_com.c
    )
    target_include_directories(${target_name} PUBLIC
        ${_path}/isp/Inc
        ${_path}/isp_param_conf
        ${isp_conf_dir}   # app-specific isp_conf.h
    )
    target_link_libraries(${target_name} PRIVATE platform)
endfunction()

message(STATUS " - stm32-mw-usb-device (USB Device core + CDC class) ")
# ST USB Device middleware (classic, bare-metal, no RTOS).
# Compiles the device Core (enumeration / EP0 state machine) and the CDC-ACM
# class. The application-specific glue (usbd_conf.h / usbd_desc.h and their .c)
# lives in interface/usb to keep this submodule pristine.
set(_usbd_path ${LIB_PATH}/stm32-mw-usb-device)
add_library(usbd_core OBJECT
    ${_usbd_path}/Core/Src/usbd_core.c
    ${_usbd_path}/Core/Src/usbd_ctlreq.c
    ${_usbd_path}/Core/Src/usbd_ioreq.c
    ${_usbd_path}/Class/CDC/Src/usbd_cdc.c
)
target_include_directories(usbd_core PUBLIC
    ${_usbd_path}/Core/Inc
    ${_usbd_path}/Class/CDC/Inc
    ${INTERFACE_PATH}/usb   # application-provided usbd_conf.h / usbd_desc.h
)
target_link_libraries(usbd_core PUBLIC platform)

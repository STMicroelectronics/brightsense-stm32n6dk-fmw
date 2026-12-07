cmake_minimum_required(VERSION 3.27)
message(STATUS "interface_usb")

# Application glue for the ST USB Device library (CDC-ACM):
#   - usbd_conf.c    : link layer between the stack and the HAL PCD driver
#   - usbd_desc.c    : device + string descriptors (VID/PID, names)
#   - usbd_cdc_if.c  : CDC media interface (RX/TX) + CDC_Transmit_HS helper
#   - usb_device.c   : top-level init (Core + CDC class + interface + start)
add_library(interface_usb OBJECT
    ${CMAKE_CURRENT_SOURCE_DIR}/usbd_conf.c
    ${CMAKE_CURRENT_SOURCE_DIR}/usbd_desc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/usbd_cdc_if.c
    ${CMAKE_CURRENT_SOURCE_DIR}/usb_device.c
)
target_include_directories(interface_usb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# usbd_core (PUBLIC) brings the USB Device Core + CDC class headers and links
# platform transitively (HAL / CMSIS).
target_link_libraries(interface_usb PUBLIC usbd_core)

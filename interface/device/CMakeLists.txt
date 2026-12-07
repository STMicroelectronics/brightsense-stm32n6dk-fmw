cmake_minimum_required(VERSION 3.27)
message(STATUS "interface_device")

add_library(interface_device_is OBJECT)
target_sources(interface_device_is PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/interface_device_is.c)
target_include_directories(interface_device_is PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(interface_device_is PRIVATE ${EXTRA_WARN_FLAG})

target_link_libraries(interface_device_is PRIVATE platform img_sensor_ll)

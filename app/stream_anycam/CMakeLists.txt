cmake_minimum_required(VERSION 3.27)

add_executable(stream_anycam ${CMAKE_CURRENT_SOURCE_DIR}/stream_anycam.c)
target_include_directories(stream_anycam PRIVATE ${INTERFACE_PATH})
target_link_libraries(stream_anycam PRIVATE
    platform
    driver_vd56g3
    driver_vd1943
    driver_vd55g1
    img_sensor
    interface_device_is
    interface_platform
    app_utils_is)

platform_custom_output(stream_anycam)

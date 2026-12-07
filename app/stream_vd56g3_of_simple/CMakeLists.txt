cmake_minimum_required(VERSION 3.27)

add_executable(stream_vd56g3_of_simple ${CMAKE_CURRENT_SOURCE_DIR}/stream_vd56g3_of_simple.c)
target_include_directories(stream_vd56g3_of_simple PRIVATE ${INTERFACE_PATH})
target_link_libraries(stream_vd56g3_of_simple PRIVATE
    platform
    driver_vd56g3
    interface_device_is
    interface_platform
    app_utils_is)

platform_custom_output(stream_vd56g3_of_simple)


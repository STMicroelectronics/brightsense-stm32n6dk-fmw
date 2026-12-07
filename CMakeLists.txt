cmake_minimum_required(VERSION 3.27)
project(brightsense-stm32n6dk-fmw VERSION 2.1.0 LANGUAGES C ASM)
message(STATUS "Project ${CMAKE_PROJECT_NAME}")


include(${CMAKE_SOURCE_DIR}/cmake/config.cmake)
include(${CMAKE_SOURCE_DIR}/cmake/utils.cmake)
include(${CMAKE_SOURCE_DIR}/cmake/platform-stm32n6570.cmake)

add_subdirectory(${LIB_PATH})

add_subdirectory(${DRIVER_PATH})
add_subdirectory(${PLATFORM_PATH})
add_subdirectory(${INTERFACE_PATH})
add_subdirectory(${APP_PATH})

cmake_minimum_required(VERSION 3.27)
message(STATUS "platform_stm32n6570-dk[FSBL]")

file(GLOB PLATFORM_FSBL_SRC_CORE ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/*.c)

if (CMAKE_BUILD_TYPE MATCHES "Coverage")
    list(REMOVE_ITEM PLATFORM_FSBL_SRC_CORE ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/syscalls.c)
    message(STATUS "platform: excluding syscalls.c")
endif()

add_library(platform_fsbl OBJECT)

target_sources(platform_fsbl
    PRIVATE
        ${PLATFORM_DRIVERS_HAL_SRC}
        ${PLATFORM_FSBL_SRC_CORE}
        ${CMAKE_CURRENT_SOURCE_DIR}/Core/Startup/startup_stm32n657x0hxq_fsbl.s
)
target_include_directories(platform_fsbl

    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Core/Inc
)

target_link_libraries(platform_fsbl
    PUBLIC
        platform_driver
    PRIVATE
        m
        c
)

#  workaround multi target
add_library(platform ALIAS platform_fsbl)

cmake_minimum_required(VERSION 3.27)
message(STATUS "platform_stm32n6570-dk")


file(GLOB PLATFORM_DRIVERS_HAL_SRC ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32N6xx_HAL_Driver/Src/*.c)

# workaround unused file
list(REMOVE_ITEM PLATFORM_DRIVERS_HAL_SRC ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32N6xx_HAL_Driver/Src/stm32n6xx_util_i3c.c)



add_library(platform_driver INTERFACE)
#target_sources(platform_driver
#    PUBLIC
#        ${PLATFORM_DRIVERS_HAL_SRC}
#)

target_include_directories(platform_driver
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32N6xx_HAL_Driver/Inc
        ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Include
        ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32N6xx/Include
)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/FSBL)

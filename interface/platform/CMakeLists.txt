cmake_minimum_required(VERSION 3.27)
message(STATUS "interface_platform")

add_library(interface_platform OBJECT)
target_sources(interface_platform PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/interface_platform.c)
target_include_directories(interface_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(interface_platform PRIVATE ${EXTRA_WARN_FLAG})

target_link_libraries(interface_platform PRIVATE platform)
target_link_libraries(interface_platform PUBLIC aps256xx)

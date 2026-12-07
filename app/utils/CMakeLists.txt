cmake_minimum_required(VERSION 3.27)
message(STATUS "app_utils")

add_library(app_utils_is OBJECT)
target_sources(app_utils_is PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app_utils_is.c)
target_include_directories(app_utils_is PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(app_utils_is PRIVATE ${EXTRA_WARN_FLAG})

target_link_libraries(app_utils_is PRIVATE img_sensor_ll  interface_platform platform)


#  ISP utils for image sensor through high-level interface, which will call the low-level ISP utils for image sensor internally.
#add_library(app_isp_utils_is OBJECT)
#target_sources(app_isp_utils_is PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app_isp_utils_is.c)
#target_include_directories(app_isp_utils_is PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
#target_compile_options(app_isp_utils_is PRIVATE ${EXTRA_WARN_FLAG})
#
#target_link_libraries(app_isp_utils_is PRIVATE platform img_sensor stm32_mw_isp  driver_vd56g3)

# Low-level ISP utils for image sensor, which will directly interact with the ISP driver and image sensor driver.
# app_isp_utils_is_ll.c includes isp_api.h -> isp_core.h -> isp_conf.h (app-specific).
# It cannot be a single shared OBJECT library.
# Call app_isp_utils_is_ll_create() from each app's CMakeLists.txt.
#
# Usage:  app_isp_utils_is_ll_create(<target_name> <stm32_mw_isp_target>)
#   target_name          : unique CMake target name  (e.g. app_isp_utils_is_ll_myapp)
#   stm32_mw_isp_target  : the per-app stm32_mw_isp target created with stm32_mw_isp_create()
function(app_isp_utils_is_ll_create target_name stm32_mw_isp_target)
    add_library(${target_name} OBJECT)
    target_sources(${target_name} PRIVATE ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/app_isp_utils_is_ll.c)
    target_include_directories(${target_name} PUBLIC ${CMAKE_CURRENT_FUNCTION_LIST_DIR})
    target_compile_options(${target_name} PRIVATE ${EXTRA_WARN_FLAG})
    target_link_libraries(${target_name} PRIVATE platform img_sensor ${stm32_mw_isp_target})
endfunction()


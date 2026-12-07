cmake_minimum_required(VERSION 3.27)

# Build per-app instances of stm32_mw_isp and app_isp_utils_is_ll,
# compiled with this app's isp_conf.h located in CMAKE_CURRENT_SOURCE_DIR.
stm32_mw_isp_create(stm32_mw_isp_vd55g1_isp ${CMAKE_CURRENT_SOURCE_DIR})
app_isp_utils_is_ll_create(app_isp_utils_is_ll_vd55g1_isp stm32_mw_isp_vd55g1_isp)

add_executable(stream_vd55g1_isp ${CMAKE_CURRENT_SOURCE_DIR}/stream_vd55g1_isp.c)
target_include_directories(stream_vd55g1_isp PRIVATE ${INTERFACE_PATH})
target_link_libraries(stream_vd55g1_isp PRIVATE
    platform
    driver_vd55g1
    img_sensor
    interface_device_is
    interface_platform
    app_utils_is
    app_isp_utils_is_ll_vd55g1_isp
    stm32_mw_isp_vd55g1_isp)

platform_custom_output(stream_vd55g1_isp)

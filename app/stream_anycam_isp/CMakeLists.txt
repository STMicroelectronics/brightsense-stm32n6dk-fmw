cmake_minimum_required(VERSION 3.27)

# Build per-app instances of stm32_mw_isp and app_isp_utils_is_ll,
# compiled with this app's isp_conf.h located in CMAKE_CURRENT_SOURCE_DIR.
stm32_mw_isp_create(stm32_mw_isp_anycam_isp ${CMAKE_CURRENT_SOURCE_DIR})
app_isp_utils_is_ll_create(app_isp_utils_is_ll_anycam_isp stm32_mw_isp_anycam_isp)

add_executable(stream_anycam_isp
    ${CMAKE_CURRENT_SOURCE_DIR}/stream_anycam_isp.c
    ${CMAKE_CURRENT_SOURCE_DIR}/isp_params_vd56g3.c
    ${CMAKE_CURRENT_SOURCE_DIR}/isp_params_vd66gy.c
    ${CMAKE_CURRENT_SOURCE_DIR}/isp_params_vd5943.c
    ${CMAKE_CURRENT_SOURCE_DIR}/isp_params_vd1943.c
    ${CMAKE_CURRENT_SOURCE_DIR}/isp_params_vd65g4.c)
target_include_directories(stream_anycam_isp PRIVATE ${INTERFACE_PATH})
target_link_libraries(stream_anycam_isp PRIVATE
    platform
    driver_vd56g3
    driver_vd1943
    driver_vd55g1
    img_sensor
    interface_device_is
    interface_platform
    app_utils_is
    app_isp_utils_is_ll_anycam_isp
    stm32_mw_isp_anycam_isp)

platform_custom_output(stream_anycam_isp)

/**
 ******************************************************************************
 * @file    stream_vd56g3_isp.c
 * @author  IMD Software Team
 * @brief   VD56G3 streaming application with ISP processing.
 *
 *          Extends the base stream with the ISP pipeline: Auto-Exposure,
 *          Auto-White-Balance and IQ tuning via ISP middleware. Uses the
 *          high-level img_sensor API for sensor control.
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 * Some of the content of this file contains AI generated output.
 ******************************************************************************
 */

#include "app_isp_utils_is.h"
#include "app_utils_is.h"
#include "img_sensor.h"
#include "img_sensor_type.h"
#include "interface_device_is.h"
#include "interface_platform.h"
#include "isp_api.h"
#include "main.h"
#include "vd56g3.h"

#include "vd66gy/vd66gy_cam6gy_084vis.h"

#define FRAME_WIDTH       800
#define FRAME_HEIGHT      600
#define FRAME_BUFFER_SIZE (FRAME_WIDTH * FRAME_HEIGHT * 3)

extern I2C_HandleTypeDef hi2c1;
extern DCMIPP_HandleTypeDef hdcmipp;
ISP_HandleTypeDef hIsp;

__attribute__((aligned(32))) __attribute__((section(".psram_section"))) volatile uint8_t buff_csi[FRAME_BUFFER_SIZE];

int app() {
    ll_img_sensor_vd56g3_ctx_t vd56g3_ll_ctx;
    img_sensor_ctx_t vd56g3;
    img_sensor_hw_config_t vd56g3_hw_config;
    img_sensor_io_t io_ctrl;
    ll_img_sensor_stream_id_t stream_img;
    app_utils_dcmipp_conf_t dcmipp_conf;
    app_utils_screen_conf_t screen_conf;
    ISP_IQParamTypeDef isp_iq_params;
    ISP_AppliHelpersTypeDef isp_appli_helpers;
    app_utils_isp_img_sensor_handle_t sensor_handle;
    img_sensor_error_t error = IMG_SENSOR_ERROR_NONE;
    ISP_StatusTypeDef isp_error;
    interface_platform_error_t platform_error;
    int ret = 0;

    // Bring up the external PSRAM before accessing buffers placed in .psram_section
    if (start_enable_ext_mem() != INTERFACE_PLATFORM_OK) {
        handle_error();
    }

    // Instantiate internal structs
    error = vd56g3_new(&vd56g3, &vd56g3_ll_ctx);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Assign IO functions (provided by the platform)
    io_ctrl = (img_sensor_io_t){
        .control_pin = interface_device_control_pin,
        .read = interface_device_read,
        .write = interface_device_write,
        .delay = interface_device_delay,
    };

    // vd56g3 hardware configuration
    vd56g3_hw_config = (img_sensor_hw_config_t) {
        .comm.i2c.address = 0x20,
        .comm.i2c.address_size = 2,
        .comm.bus = BUS_TYPE_I2C,
        .comm.bus_handler = &hi2c1,
        .ext_clock = 12000000U,
        .mipi = {
            .lane_count = 2,
            .clock_lane = { .phys_id = 0, .swap_polarity = true },
            .data_lanes = {
                { .phys_id = 1, .swap_polarity = true },
                { .phys_id = 2, .swap_polarity = true },
            },
            .bitrate = 1608000000
        },
    };

    // This example make use of one single stream
    stream_img = (ll_img_sensor_stream_id_t){ .id = 0, .type = LL_IMG_SENSOR_STREAM_TYPE_IMG };

    // vd56g3 initialization
    error = img_sensor_init(&vd56g3, &vd56g3_hw_config, &io_ctrl);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure frame size
    error = img_sensor_set_frame_size(&vd56g3, FRAME_WIDTH, FRAME_HEIGHT);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure ISP
    isp_iq_params = ISP_IQParamCacheInit_VD66GY;
    isp_appli_helpers = (ISP_AppliHelpersTypeDef){
        .GetSensorInfo = GetSensorInfo,
        .SetSensorGain = SetSensorGain,
        .GetSensorGain = GetSensorGain,
        .SetSensorExposure = SetSensorExposure,
        .GetSensorExposure = GetSensorExposure,
        .StartPreview = NULL,
        .StopPreview = NULL,
        .DumpFrame = NULL,
        .SetSensorTestPattern = NULL,
    };
    sensor_handle = (app_utils_isp_img_sensor_handle_t){ .ctx = &vd56g3, .stream_id = stream_img };

    // Synchronize ISP settings with Sensor settings
    if (!isp_iq_params.AECAlgo.enable) {
        error = img_sensor_set_exposure_gain(&vd56g3, 0, 0, 0, IMG_SENSOR_EXPOSURE_MODE_AUTO);
        if (error != IMG_SENSOR_ERROR_NONE) {
            handle_error();
        }
    }
    isp_iq_params.statAreaStatic = (ISP_StatAreaTypeDef){
        .X0 = 0,
        .Y0 = 0,
        .XSize = FRAME_WIDTH,
        .YSize = FRAME_HEIGHT,
    };

    // Extract Sensor settings and configure DCMIPP / Screen accordingly
    ret = app_utils_img_sensor_extract_dcmipp_conf(&vd56g3, (uint32_t *)buff_csi, &dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }
    ret = app_utils_apply_dcmipp_conf(&dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }

    ret = app_utils_img_sensor_extract_screen_conf(&vd56g3, (uint32_t *)buff_csi, &screen_conf);
    if (ret != 0) {
        handle_error();
    }
    ret = app_utils_screen_apply_conf(&screen_conf);
    if (ret != 0) {
        handle_error();
    }

    // Initialize ISP, register DCMIPP callbacks then start ISP
    isp_error = ISP_Init(&hIsp, &hdcmipp, (uint32_t)&sensor_handle, &isp_appli_helpers, &isp_iq_params);
    if (isp_error != ISP_OK) {
        handle_error();
    }
    platform_error = interface_subscribe_callback_DCMIPP_VsyncEventCallback(isp_process_vsync);
    if (platform_error != INTERFACE_PLATFORM_OK) {
        handle_error();
    }
    platform_error = interface_subscribe_callback_DCMIPP_FrameEventCallback(isp_process_frame);
    if (platform_error != INTERFACE_PLATFORM_OK) {
        handle_error();
    }
    isp_error = ISP_Start(&hIsp);
    if (isp_error != ISP_OK) {
        handle_error();
    }

    // Start sensor streaming
    error = img_sensor_start(&vd56g3);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    while (1) {
        isp_error = ISP_BackgroundProcess(&hIsp);
        if (isp_error != ISP_OK) {
            handle_error();
        }
    }

    return 0;
}

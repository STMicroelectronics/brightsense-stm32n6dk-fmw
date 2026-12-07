/**
 ******************************************************************************
 * @file    stream_vd1943_isp.c
 * @author  IMD Software Team
 * @brief   VD1943 streaming application with ISP processing.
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
#include "ll_img_sensor.h"
#include "main.h"
#include "vd1943.h"
#include "vd1943/vd1943_steval-1943mc1.h"

/* Sensor selected resolution : 2400x1440 */
#define SENSOR_WIDTH  2400
#define SENSOR_HEIGHT 1440

/* Display resolution : 800x480 (sensor output downscaled by 3x)*/
#define FRAME_WIDTH  800
#define FRAME_HEIGHT 480

#define FRAME_BUFFER_SIZE (FRAME_WIDTH * FRAME_HEIGHT * 3)

extern I2C_HandleTypeDef hi2c1;
extern DCMIPP_HandleTypeDef hdcmipp;
ISP_HandleTypeDef hIsp;

__attribute__((aligned(32))) __attribute__((section(".psram_section"))) volatile uint8_t buff_csi[FRAME_BUFFER_SIZE];

int app() {
    ll_img_sensor_vd1943_ctx_t vd1943_ll_ctx;
    img_sensor_ctx_t vd1943;
    img_sensor_hw_config_t vd1943_hw_config;
    img_sensor_io_t io_ctrl;
    img_sensor_pixel_pattern_t pixel_pattern;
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
    error = vd1943_new(&vd1943, &vd1943_ll_ctx);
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

    // vd1943 hardware configuration
    vd1943_hw_config = (img_sensor_hw_config_t) {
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
            .bitrate = 2400000000,
        },
    };

    // This example make use of one single stream
    stream_img = (ll_img_sensor_stream_id_t){ .id = 0, .type = LL_IMG_SENSOR_STREAM_TYPE_IMG };

    // vd1943 initialization
    error = img_sensor_init(&vd1943, &vd1943_hw_config, &io_ctrl);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure frame size
    error = img_sensor_set_frame_size(&vd1943, SENSOR_WIDTH, SENSOR_HEIGHT);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure ISP
    isp_iq_params = ISP_IQParamCacheInit_VD1943;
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
    sensor_handle = (app_utils_isp_img_sensor_handle_t){ .ctx = &vd1943, .stream_id = stream_img };

    // Synchronize ISP settings with Sensor settings
    isp_iq_params.statAreaStatic = (ISP_StatAreaTypeDef){
        .X0 = 0,
        .Y0 = 0,
        .XSize = FRAME_WIDTH,
        .YSize = FRAME_HEIGHT,
    };

    // Extract Sensor settings and configure DCMIPP / Screen accordingly
    ret = app_utils_img_sensor_extract_dcmipp_conf(&vd1943, (uint32_t *)buff_csi, &dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }

    /* Override the DCMIPP pipe output size: the sensor delivers
     * SENSOR_WIDTH x SENSOR_HEIGHT but we want FRAME_WIDTH x FRAME_HEIGHT in the
     * framebuffer. */
    dcmipp_conf.pipe[0].output_width = FRAME_WIDTH;
    dcmipp_conf.pipe[0].output_height = FRAME_HEIGHT;
    dcmipp_conf.pipe[0].line_stride = 0;

    ret = app_utils_apply_dcmipp_conf(&dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }

    ret = app_utils_img_sensor_extract_screen_conf(&vd1943, (uint32_t *)buff_csi, &screen_conf);
    if (ret != 0) {
        handle_error();
    }

    /* Override the Screen configuration to match the actual DCMIPP framebuffer. */
    screen_conf.width = FRAME_WIDTH;
    screen_conf.height = FRAME_HEIGHT;
    screen_conf.layer[0].width = FRAME_WIDTH;
    screen_conf.layer[0].height = FRAME_HEIGHT;
    ret = app_utils_screen_apply_conf(&screen_conf);
    if (ret != 0) {
        handle_error();
    }

    // Get pixel pattern and configure ISP demosaicing accordingly
    ret = img_sensor_get_pixel_pattern(&vd1943, &pixel_pattern);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    isp_error = app_utils_isp_pixel_pattern_to_bayer(pixel_pattern, &isp_iq_params.demosaicing.type);
    if (isp_error != 0) {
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
    error = img_sensor_start(&vd1943);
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

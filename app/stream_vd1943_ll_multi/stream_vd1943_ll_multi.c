/**
 ******************************************************************************
 * @file    stream_vd1943_ll_multi.c
 * @author  IMD Software Team
 * @brief   VD1943 streaming application using the low-level sensor API.
 *
 *          Drives the sensor through ll_img_sensor for fine-grained control:
 *          stream selection, pixel depth, data type and register-level
 *          exposure. Intended for use cases requiring direct sensor register
 *          access.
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

#include "app_utils_is.h"
#include "app_isp_utils_is.h"
#include "img_sensor_type.h"
#include "interface_device_is.h"
#include "interface_platform.h"
#include "isp_api.h"
#include "ll_img_sensor.h"
#include "main.h"
#include "stm32n6xx_hal.h"
#include "vd1943.h"
#include "vd1943/vd1943_steval-1943mc1.h"
#include <stdint.h>

/*
 * Multi Stream example:
 * +------------------+------------------+
 * |                  |                  |
 * |     STREAM0      |     STREAM1      |
 * | GS / IR / RAW8   | GS / RGB / RAW10 |
 * |     400x480      |     400x480      |
 * | [Cam: 1600x1920] | [Cam: 1600x1920] |
 * |                  |                  |
 * +------------------+------------------+
 *
 * Display resolution : 800x480
 */



/* framebuffer dimensions */
#define FRAME_WIDTH  400U
#define FRAME_HEIGHT 480U
#define FRAME_BUFFER_SIZE (FRAME_WIDTH * FRAME_HEIGHT * 3U)

/* Sensor selected resolution : 4x the displayed image area. */
#define SENSOR_WIDTH  (FRAME_WIDTH * 4U)
#define SENSOR_HEIGHT (FRAME_HEIGHT * 4U)

extern I2C_HandleTypeDef hi2c1;
extern DCMIPP_HandleTypeDef hdcmipp;
ISP_HandleTypeDef hIsp;

__attribute__((aligned(32)))
__attribute__((section(".psram_section"))) volatile uint8_t buff_csi_pipe1[FRAME_BUFFER_SIZE];
__attribute__((aligned(32)))
__attribute__((section(".psram_section"))) volatile uint8_t buff_csi_pipe2[FRAME_BUFFER_SIZE];

int app() {
    ll_img_sensor_vd1943_ctx_t vd1943_ll_ctx;
    img_sensor_ctx_t vd1943;
    img_sensor_hw_config_t vd1943_hw_config;
    img_sensor_io_t io_ctrl;
    ll_img_sensor_stream_id_t stream_ir;
    ll_img_sensor_stream_id_t stream_rgb;
    ll_img_sensor_stream_capabilities_t stream_capabilities;
    ll_img_sensor_stream_ctrl_t stream_ctrl;
    ll_img_sensor_vd1943_ctrl_shutter_mode_t shutter_mode;
    ll_img_sensor_vd1943_ctrl_pixel_pattern_t pixel_pattern;
    ll_img_sensor_selection_t selection_config;
    ll_img_sensor_expo_gain_t expo_config;
    app_utils_dcmipp_conf_t dcmipp_conf;
    app_utils_screen_conf_t screen_conf;
    ISP_IQParamTypeDef isp_iq_params;
    ISP_AppliHelpersTypeDef isp_appli_helpers;
    app_utils_isp_img_sensor_handle_t sensor_handle;
    img_sensor_error_t error = IMG_SENSOR_ERROR_NONE;
    ll_img_sensor_vd1943_ctrl_fw_error_t fw_error;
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
    vd1943_hw_config = (img_sensor_hw_config_t){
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
            .bitrate = 2100000000,
        },
    };

    // This example makes use of two image streams: IR and RGB
    stream_ir = (ll_img_sensor_stream_id_t){ .id = 0, .type = LL_IMG_SENSOR_STREAM_TYPE_IMG };
    stream_rgb = (ll_img_sensor_stream_id_t){ .id = 1, .type = LL_IMG_SENSOR_STREAM_TYPE_IMG };

    // vd1943 initialization
    error = vd1943.init(&vd1943, &vd1943_hw_config, &io_ctrl);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    /* IR Stream configuration : Global Shutter / IR pixel / RAW8 ---------- */

    shutter_mode = (ll_img_sensor_vd1943_ctrl_shutter_mode_t){ .stream_id = stream_ir, .type = VD1943_GLOBAL_SHUTTER };
    error = vd1943.set_ctrl(&vd1943, LL_IMG_SENSOR_CTRL_SHUTTER_MODE, &shutter_mode);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    pixel_pattern = (ll_img_sensor_vd1943_ctrl_pixel_pattern_t){ .stream_id = stream_ir, .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_IR };
    error = vd1943.set_ctrl(&vd1943, LL_IMG_SENSOR_CTRL_PIXEL_PATTERN, &pixel_pattern);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure frame size
    selection_config = (ll_img_sensor_selection_t){ .x_start = 0,
                                                    .y_start = 0,
                                                    .x_end = SENSOR_WIDTH - 1,
                                                    .y_end = SENSOR_HEIGHT - 1,
                                                    .binning = IMG_SENSOR_BINNING_OFF,
                                                    .subsampling = IMG_SENSOR_SUBSAMPLING_OFF };
    error = vd1943.set_selection(&vd1943, stream_ir, selection_config);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure pixel depth to 8 bpp and configure stream (datatype) accordingly on virtual channel 0
    error = vd1943.set_pixel_depth(&vd1943, stream_ir, IMG_SENSOR_PIXEL_DEPTH_8);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    stream_ctrl = (ll_img_sensor_stream_ctrl_t){ .enable = true, .virtual_channel = 0, .data_type = 0x2A };
    error = vd1943.set_stream_ctrl(&vd1943, stream_ir, stream_ctrl);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Given Shutter mode, frame size and pixel depth, set the maximum frame rate by configuring timings to minimum supported value
    error = vd1943.get_stream_capabilities(&vd1943, stream_ir, &stream_capabilities);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    error = vd1943.set_frame_length(&vd1943, stream_ir, stream_capabilities.frame_length.min);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure Exposure and Gain (Again = 3x, Dgain = 1x)
    expo_config = (ll_img_sensor_expo_gain_t){
        .mode = IMG_SENSOR_EXPOSURE_MODE_MANUAL,
        .config.manual = {
            .exposure_time = 1500,
            .gain_analog = 0x0B,
            .gain_digital = 0x100,
        },
    };
    error = vd1943.set_exposure(&vd1943, stream_ir, expo_config);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    /* RGB Stream configuration : Global Shutter / RGB pixel / RAW10 ---------- */

    shutter_mode = (ll_img_sensor_vd1943_ctrl_shutter_mode_t){ .stream_id = stream_rgb, .type = VD1943_GLOBAL_SHUTTER };
    error = vd1943.set_ctrl(&vd1943, LL_IMG_SENSOR_CTRL_SHUTTER_MODE, &shutter_mode);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    pixel_pattern = (ll_img_sensor_vd1943_ctrl_pixel_pattern_t){ .stream_id = stream_rgb, .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_GBRG };
    error = vd1943.set_ctrl(&vd1943, LL_IMG_SENSOR_CTRL_PIXEL_PATTERN, &pixel_pattern);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure frame size (same as IR stream)
    error = vd1943.set_selection(&vd1943, stream_rgb, selection_config);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure pixel depth to 10 bpp and configure stream (datatype) accordingly on virtual channel 1
    error = vd1943.set_pixel_depth(&vd1943, stream_rgb, IMG_SENSOR_PIXEL_DEPTH_10);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    stream_ctrl = (ll_img_sensor_stream_ctrl_t){ .enable = true, .virtual_channel = 1, .data_type = 0x2B };
    error = vd1943.set_stream_ctrl(&vd1943, stream_rgb, stream_ctrl);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Given Shutter mode, frame size and pixel depth, set the maximum frame rate by configuring timings to minimum supported value
    error = vd1943.get_stream_capabilities(&vd1943, stream_rgb, &stream_capabilities);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    error = vd1943.set_line_length(&vd1943, stream_rgb, stream_capabilities.line_length.min);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    error = vd1943.set_frame_length(&vd1943, stream_rgb, stream_capabilities.frame_length.min);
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
    sensor_handle = (app_utils_isp_img_sensor_handle_t){ .ctx = &vd1943, .stream_id = stream_rgb };

    // Synchronize ISP settings with Sensor settings
    isp_iq_params.statAreaStatic = (ISP_StatAreaTypeDef){
        .X0 = 0,
        .Y0 = 0,
        .XSize = FRAME_WIDTH,
        .YSize = FRAME_HEIGHT,
    };

    // Get pixel pattern (LL API) and configure ISP demosaicing accordingly
    error = vd1943.get_pixel_pattern(&vd1943, stream_rgb, &pixel_pattern.pixel_pattern);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    isp_error = app_utils_isp_pixel_pattern_to_bayer(pixel_pattern.pixel_pattern, &isp_iq_params.demosaicing.type);
    if (isp_error != ISP_OK) {
        handle_error();
    }

    // Extract Sensor settings and configure DCMIPP / Screen accordingly
    ret = app_utils_img_sensor_extract_dcmipp_conf_multi(
        &vd1943, (app_utils_pipe_stream_mapping_t){ .frame_buffer_address = NULL },
        (app_utils_pipe_stream_mapping_t){
            .stream_id = stream_rgb,
            .frame_buffer_address = (uint32_t *)buff_csi_pipe2,
        },
        (app_utils_pipe_stream_mapping_t){
            .stream_id = stream_ir,
            .frame_buffer_address = (uint32_t *)buff_csi_pipe1,
        },
        &dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }

    /* Override the DCMIPP pipe output size: the sensor delivers
     * SENSOR_WIDTH x SENSOR_HEIGHT but we want FRAME_WIDTH x ACTIVE_HEIGHT
     * in the framebuffer. */
    dcmipp_conf.pipe[1].output_width = FRAME_WIDTH;
    dcmipp_conf.pipe[1].output_height = FRAME_HEIGHT;
    dcmipp_conf.pipe[1].line_stride = 0;
    dcmipp_conf.pipe[2].output_width = FRAME_WIDTH;
    dcmipp_conf.pipe[2].output_height = FRAME_HEIGHT;
    dcmipp_conf.pipe[2].line_stride = 0;

    ret = app_utils_apply_dcmipp_conf(&dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }

    ret = app_utils_img_sensor_extract_screen_conf_dual(
        &vd1943, (ll_img_sensor_stream_id_t){ .id = 0, .type = LL_IMG_SENSOR_STREAM_TYPE_IMG },
        (uint32_t *)buff_csi_pipe1, (ll_img_sensor_stream_id_t){ .id = 1, .type = LL_IMG_SENSOR_STREAM_TYPE_IMG },
        (uint32_t *)buff_csi_pipe2, &screen_conf);
    if (ret != 0) {
        handle_error();
    }

    /* Override the Screen configuration to match the actual DCMIPP framebuffer. */
    screen_conf.layer[0].x_offset = 0;
    screen_conf.layer[0].width = FRAME_WIDTH;
    screen_conf.layer[0].height = FRAME_HEIGHT;
    screen_conf.layer[1].x_offset = FRAME_WIDTH;
    screen_conf.layer[1].width = FRAME_WIDTH;
    screen_conf.layer[1].height = FRAME_HEIGHT;
    screen_conf.width = FRAME_WIDTH * 2;
    screen_conf.height = FRAME_HEIGHT;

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

    // Start streaming
    error = vd1943.start(&vd1943);
    if (error != IMG_SENSOR_ERROR_NONE) {
        error = vd1943.get_ctrl(&vd1943, LL_IMG_SENSOR_CTRL_FW_ERROR, &fw_error);
        if (error != IMG_SENSOR_ERROR_NONE) {
            handle_error();
        }
    }

    while (1) {
        isp_error = ISP_BackgroundProcess(&hIsp);
        if (isp_error != ISP_OK) {
            handle_error();
        }
    }

    return 0;
}

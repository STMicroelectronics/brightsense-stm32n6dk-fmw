/**
 ******************************************************************************
 * @file    stream_vd56g3_ll.c
 * @author  IMD Software Team
 * @brief   VD56G3 streaming application using the low-level sensor API.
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
#include "img_sensor_type.h"
#include "interface_device_is.h"
#include "interface_platform.h"
#include "ll_img_sensor.h"
#include "main.h"
#include "vd56g3.h"

#define FRAME_WIDTH       800
#define FRAME_HEIGHT      600
#define FRAME_BUFFER_SIZE (FRAME_WIDTH * FRAME_HEIGHT * 3)

extern I2C_HandleTypeDef hi2c1;

__attribute__((aligned(32))) __attribute__((section(".psram_section"))) volatile uint8_t buff_csi[FRAME_BUFFER_SIZE];

int app() {
    ll_img_sensor_vd56g3_ctx_t vd56g3_ll_ctx;
    img_sensor_ctx_t vd56g3;
    img_sensor_hw_config_t vd56g3_hw_config;
    img_sensor_io_t io_ctrl;
    ll_img_sensor_stream_id_t stream_id;
    ll_img_sensor_stream_capabilities_t stream_capabilities;
    ll_img_sensor_stream_ctrl_t stream_ctrl;
    ll_img_sensor_selection_t selection_config;
    ll_img_sensor_expo_gain_t expo_config;
    app_utils_dcmipp_conf_t dcmipp_conf;
    app_utils_screen_conf_t screen_conf;
    img_sensor_error_t error = IMG_SENSOR_ERROR_NONE;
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
    stream_id = (ll_img_sensor_stream_id_t){ .id = 0, .type = LL_IMG_SENSOR_STREAM_TYPE_IMG };

    // vd56g3 initialization
    error = vd56g3.init(&vd56g3, &vd56g3_hw_config, &io_ctrl);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure frame size
    selection_config = (ll_img_sensor_selection_t){ .x_start = 0,
                                                    .y_start = 0,
                                                    .x_end = FRAME_WIDTH - 1,
                                                    .y_end = FRAME_HEIGHT - 1,
                                                    .binning = IMG_SENSOR_BINNING_OFF,
                                                    .subsampling = IMG_SENSOR_SUBSAMPLING_OFF };
    error = vd56g3.set_selection(&vd56g3, stream_id, selection_config);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure pixel depth to 8 bpp and configure stream (datatype) accordingly
    error = vd56g3.set_pixel_depth(&vd56g3, stream_id, IMG_SENSOR_PIXEL_DEPTH_8);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    stream_ctrl = (ll_img_sensor_stream_ctrl_t){ .enable = true, .virtual_channel = 0, .data_type = 0x2A };
    error = vd56g3.set_stream_ctrl(&vd56g3, stream_id, stream_ctrl);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure to maximum frame rate by setting frame length to minimum supported value
    error = vd56g3.get_stream_capabilities(&vd56g3, stream_id, &stream_capabilities);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    error = vd56g3.set_frame_length(&vd56g3, stream_id, stream_capabilities.frame_length.min);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure Sensor to Auto-Expo mode
    expo_config.mode = IMG_SENSOR_EXPOSURE_MODE_AUTO;
    error = vd56g3.set_exposure(&vd56g3, stream_id, expo_config);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Extract Sensor settings and configure DCMIPP / Screen accordingly
    ret = app_utils_img_sensor_extract_dcmipp_conf_advance(&vd56g3, stream_id, (uint32_t *)buff_csi, &dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }
    ret = app_utils_apply_dcmipp_conf(&dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }

    ret = app_utils_img_sensor_extract_screen_conf_advance(&vd56g3, stream_id, (uint32_t *)buff_csi, &screen_conf);
    if (ret != 0) {
        handle_error();
    }
    ret = app_utils_screen_apply_conf(&screen_conf);
    if (ret != 0) {
        handle_error();
    }

    // Start streaming
    error = vd56g3.start(&vd56g3);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    while (1) {
    }

    return 0;
}

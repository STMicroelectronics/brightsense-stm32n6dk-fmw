/**
 ******************************************************************************
 * @file    stream_vd56g3.c
 * @author  IMD Software Team
 * @brief   Minimal VD56G3 camera streaming application.
 *
 *          Basic RGB capture pipeline: VD56G3 sensor -> DCMIPP -> display. Uses
 *          the high-level img_sensor API for sensor init and configuration. No
 *          ISP processing; serves as a baseline for camera bring-up.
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
#include "img_sensor.h"
#include "img_sensor_type.h"
#include "interface_device_is.h"
#include "interface_platform.h"
#include "main.h"
#include "vd56g3.h"

#define FRAME_WIDTH       640
#define FRAME_HEIGHT      480
#define FRAME_BUFFER_SIZE (FRAME_WIDTH * FRAME_HEIGHT * 3)

extern I2C_HandleTypeDef hi2c1;

__attribute__((aligned(32))) __attribute__((section(".psram_section"))) volatile uint8_t buff_csi[FRAME_BUFFER_SIZE];

int app() {
    ll_img_sensor_vd56g3_ctx_t vd56g3_ll_ctx;
    img_sensor_ctx_t vd56g3;
    img_sensor_hw_config_t vd56g3_hw_config;
    img_sensor_io_t io_ctrl;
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

    // Configure Sensor to Auto-Expo mode
    error = img_sensor_set_exposure_gain(&vd56g3, 0, 0, 0, IMG_SENSOR_EXPOSURE_MODE_AUTO);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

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

    // Start streaming
    error = img_sensor_start(&vd56g3);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    while (1) {
    }

    return 0;
}

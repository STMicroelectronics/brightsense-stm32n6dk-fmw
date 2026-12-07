/**
 ******************************************************************************
 * @file    stream_vd1943.c
 * @author  IMD Software Team
 * @brief   Minimal VD1943 camera streaming application.
 *
 *          Basic capture pipeline: VD1943 sensor -> DCMIPP -> display. Uses the
 *          high-level img_sensor API for sensor init and configuration. No ISP
 *          processing; serves as a baseline for camera bring-up.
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
#include "vd1943.h"

/* Sensor selected resolution : 2400x1440 */
#define SENSOR_WIDTH  2400
#define SENSOR_HEIGHT 1440

/* Display resolution : 800x480 (sensor output downscaled by 3x)*/
#define FRAME_WIDTH  800
#define FRAME_HEIGHT 480

#define FRAME_BUFFER_SIZE (FRAME_WIDTH * FRAME_HEIGHT * 3)

extern I2C_HandleTypeDef hi2c1;

__attribute__((aligned(32))) __attribute__((section(".psram_section"))) volatile uint8_t buff_csi[FRAME_BUFFER_SIZE];

int app() {
    ll_img_sensor_vd1943_ctx_t vd1943_ll_ctx;
    img_sensor_ctx_t vd1943;
    img_sensor_hw_config_t vd1943_hw_config;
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

    // Manual exposure and gain
    error = img_sensor_set_exposure_gain(&vd1943, 3.0f, 1.0f, 5000, IMG_SENSOR_EXPOSURE_MODE_MANUAL);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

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

    // Start streaming
    error = img_sensor_start(&vd1943);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    while (1) {
    }

    return 0;
}

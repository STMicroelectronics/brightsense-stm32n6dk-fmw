/**
 ******************************************************************************
 * @file    stream_vd56g3_of_simple.c
 * @author  IMD Software Team
 * @brief   Simplified VD56G3 Optical-Flow demo for fast bringup.
 *
 *          Lightweight OF application: captures the OF data stream and overlays
 *          basic markers on the image. No ISP integration; designed for fast
 *          prototyping and debug of VD56G3 motion detection features.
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
#include "stm32n6xx_hal.h"
#include "vd56g3.h"

#define FRAME_WIDTH       640
#define FRAME_HEIGHT      480
#define FRAME_BUFFER_SIZE (FRAME_WIDTH * FRAME_HEIGHT * 3)
#define OF_DESC_COUNT     2048u

#define OF_MARKER_HALF_SIZE         2
#define OF_WHITE                    255
#define PIXEL_IDX(x, y, width)      ((y) * (width) * 3 + (x) * 3)
#define PIXEL_IDX_MONO(x, y, width) ((y) * (width) + (x))

extern I2C_HandleTypeDef hi2c1;

__attribute__((aligned(32))) __attribute__((section(".psram_section"))) volatile uint8_t buff_csi[FRAME_BUFFER_SIZE];
__attribute__((aligned(32))) __attribute__((
    section(".psram_section"))) volatile uint8_t buff_csi_of[sizeof(img_sensor_vd56g3_of_descriptor_t) * OF_DESC_COUNT];

static void draw_white_pixel(uint8_t *buff, uint32_t frame_width, uint32_t frame_height, int x, int y) {
    if (x < 0 || x >= frame_width || y < 0 || y >= frame_height) {
        return;
    }

    int idx = PIXEL_IDX(x, y, frame_width);
    buff[idx] = OF_WHITE;
    buff[idx + 1] = OF_WHITE;
    buff[idx + 2] = OF_WHITE;
}

static void draw_flow_marker(uint8_t *buff, uint32_t frame_width, uint32_t frame_height, int x, int y) {
    for (int py = y - OF_MARKER_HALF_SIZE; py <= y + OF_MARKER_HALF_SIZE; ++py) {
        for (int px = x - OF_MARKER_HALF_SIZE; px <= x + OF_MARKER_HALF_SIZE; ++px) {
            draw_white_pixel(buff, frame_width, frame_height, px, py);
        }
    }
}

static void draw_flow_marker_mono(uint8_t *buff, uint32_t frame_width, uint32_t frame_height, int x, int y) {
    for (int py = y - OF_MARKER_HALF_SIZE; py <= y + OF_MARKER_HALF_SIZE; ++py) {
        for (int px = x - OF_MARKER_HALF_SIZE; px <= x + OF_MARKER_HALF_SIZE; ++px) {
            if (px < 0 || px >= frame_width || py < 0 || py >= frame_height) {
                continue;
            }
            int idx = PIXEL_IDX_MONO(px, py, frame_width);
            buff[idx] = OF_WHITE;
        }
    }
}

int app() {
    ll_img_sensor_vd56g3_ctx_t vd56g3_ll_ctx;
    img_sensor_ctx_t vd56g3;
    img_sensor_hw_config_t vd56g3_hw_config;
    img_sensor_io_t io_ctrl;
    ll_img_sensor_stream_id_t stream_img;
    ll_img_sensor_stream_id_t stream_of;
    ll_img_sensor_stream_ctrl_t stream_ctrl_img;
    ll_img_sensor_stream_ctrl_t stream_ctrl_of;
    ll_img_sensor_selection_t selection_config;
    ll_img_sensor_expo_gain_t expo_config;
    img_sensor_pixel_pattern_t pixel_pattern;
    uint32_t frame_length;
    uint32_t fps;
    bool rounded;
    ll_img_sensor_vd56g3_ctrl_optical_flow_t of_ctrls;
    app_utils_dcmipp_conf_t dcmipp_conf;
    app_utils_screen_conf_t screen_conf;
    img_sensor_error_t error = IMG_SENSOR_ERROR_NONE;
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
    stream_of = (ll_img_sensor_stream_id_t){ .id = 0, .type = LL_IMG_SENSOR_STREAM_TYPE_OF };

    // vd56g3 initialization
    error = vd56g3.init(&vd56g3, &vd56g3_hw_config, &io_ctrl);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Retrieve pixel pattern to properly display corners
    error = vd56g3.get_pixel_pattern(&vd56g3, stream_img, &pixel_pattern);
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
    error = vd56g3.set_selection(&vd56g3, stream_img, selection_config);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure Image Stream (pixel depth to 8 bpp and datatype accordingly)
    error = vd56g3.set_pixel_depth(&vd56g3, stream_img, IMG_SENSOR_PIXEL_DEPTH_8);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    stream_ctrl_img = (ll_img_sensor_stream_ctrl_t){ .enable = true, .virtual_channel = 0, .data_type = 0x2A };
    error = vd56g3.set_stream_ctrl(&vd56g3, stream_img, stream_ctrl_img);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure the sensor to 50FPS
    fps = 50;
    error = vd56g3.conv.us_to_lines(&vd56g3, stream_img, 1000000 / fps, &frame_length, &rounded);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    error = vd56g3.set_frame_length(&vd56g3, stream_img, frame_length);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure Sensor to Auto-Expo mode
    expo_config.mode = IMG_SENSOR_EXPOSURE_MODE_AUTO;
    error = vd56g3.set_exposure(&vd56g3, stream_img, expo_config);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure Optical Flow : enable stream, configure ROI and adjust controls
    stream_ctrl_of = (ll_img_sensor_stream_ctrl_t){ .enable = true, .virtual_channel = 0, .data_type = 0x12 };
    error = vd56g3.set_stream_ctrl(&vd56g3, stream_of, stream_ctrl_of);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    error = vd56g3.set_selection(&vd56g3, stream_of, selection_config);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    of_ctrls.stream_id = stream_of;
    error = vd56g3.get_ctrl(&vd56g3, LL_IMG_SENSOR_CTRL_OF, &of_ctrls);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    of_ctrls.interleaved_mode = 1;
    of_ctrls.fast_corner_val = 9;
    of_ctrls.fast_init_thr = 10;
    of_ctrls.fast_min_thr = 10;
    of_ctrls.fast_max_thr = 256;
    error = vd56g3.set_ctrl(&vd56g3, LL_IMG_SENSOR_CTRL_OF, &of_ctrls);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure DCMIPP with 2 pipes: Pipe 0 for the image stream and Pipe 1 for the OF stream
    ret = app_utils_img_sensor_extract_dcmipp_conf_advance(&vd56g3, stream_img, (uint32_t *)buff_csi, &dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }
    dcmipp_conf.pipe[1].enable = stream_ctrl_of.enable;
    dcmipp_conf.pipe[1].pipe = 0;
    dcmipp_conf.pipe[1].virtual_channel = stream_ctrl_of.virtual_channel;
    dcmipp_conf.pipe[1].data_type = stream_ctrl_of.data_type;
    dcmipp_conf.pipe[1].data_type_format = DCMIPP_CSI_DT_BPP8;
    dcmipp_conf.pipe[1].frame_sampling_rate = DCMIPP_FRAME_RATE_ALL;
    dcmipp_conf.pipe[1].line_stride = of_ctrls.packet_size;
    dcmipp_conf.pipe[1].pixel_packer_format = DCMIPP_PIXEL_PACKER_FORMAT_MONO_Y8_G8_1;
    dcmipp_conf.pipe[1].frame_buffer_address = (uint32_t)buff_csi_of;
    dcmipp_conf.pipe[1].disable_share = false;
    dcmipp_conf.pipe[1].enable_demosaic = false;
    ret = app_utils_apply_dcmipp_conf(&dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }

    // Configure Screen
    ret = app_utils_img_sensor_extract_screen_conf_advance(&vd56g3, stream_img, (uint32_t *)buff_csi, &screen_conf);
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

    // Display Optical Flow Corners
    while (1) {
        platform_error = platform_wait_for_event(PLATFORM_EVENT_FRAME_PIPE0, 1000);
        if (platform_error) {
            handle_error();
        }

        platform_error = platform_acknowledge_event(PLATFORM_EVENT_FRAME_PIPE0);
        if (platform_error) {
            handle_error();
        }

        for (uint32_t i = 0; i < OF_DESC_COUNT; i++) {
            img_sensor_vd56g3_of_descriptor_t desc = ((img_sensor_vd56g3_of_descriptor_t *)buff_csi_of)[i];
            // No more descriptor, break the loop
            if (desc.x == 0 && desc.y == 0 && desc.dx == 0 && desc.dy == 0 && desc.best1 == 0 && desc.best2 == 0) {
                break;
            }

            // Filter out descriptors with low confidence
            if ((uint32_t)desc.best2 < (4u * (uint32_t)desc.best1)) {
                continue;
            }

            // Draw corners
            if (pixel_pattern == IMG_SENSOR_PIXEL_PATTERN_MONO) {
                draw_flow_marker_mono((uint8_t *)buff_csi, FRAME_WIDTH, FRAME_HEIGHT, desc.x, desc.y);
            } else {
                draw_flow_marker((uint8_t *)buff_csi, FRAME_WIDTH, FRAME_HEIGHT, desc.x, desc.y);
            }
        }

        // clean of buffer after processing
        memset((void *)buff_csi_of, 0, sizeof(buff_csi_of));
    }

    return 0;
}

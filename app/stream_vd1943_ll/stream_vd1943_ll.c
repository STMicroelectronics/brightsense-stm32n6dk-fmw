/**
 ******************************************************************************
 * @file    stream_vd1943_ll.c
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
#include "img_sensor_type.h"
#include "interface_device_is.h"
#include "interface_platform.h"
#include "ll_img_sensor.h"
#include "main.h"
#include "stm32n6xx_hal_dcmipp.h"
#include "vd1943.h"

/* Display resolution : 800x480 */
#define FRAME_WIDTH  800U
#define FRAME_HEIGHT 480U
#define FRAME_BUFFER_SIZE (FRAME_WIDTH * FRAME_HEIGHT * 3U)

#define BOTTOM_BAND_HEIGHT 32U
#define ACTIVE_HEIGHT      (FRAME_HEIGHT - BOTTOM_BAND_HEIGHT)

/* Sensor selected resolution : 3x the displayed image area. */
#define SENSOR_WIDTH  (FRAME_WIDTH * 3U)
#define SENSOR_HEIGHT (ACTIVE_HEIGHT * 3U)

#define GLYPH_W         5
#define GLYPH_H         7
#define GLYPH_SCALE     2
#define GLYPH_SPACING   4

extern I2C_HandleTypeDef hi2c1;
extern DCMIPP_HandleTypeDef hdcmipp;

__attribute__((aligned(32))) __attribute__((section(".psram_section"))) volatile uint8_t buff_display[FRAME_BUFFER_SIZE];

/* -----------------------------------------------------------------------------
 * Helpers for monochrome FPS overlay rendering.
 */

static inline void set_pixel_bw(uint8_t *buff, int x, int y, uint8_t value) {
    uint32_t idx;

    if ((x < 0) || (y < 0) || ((uint32_t)x >= FRAME_WIDTH) || ((uint32_t)y >= FRAME_HEIGHT)) {
        return;
    }

    idx = ((uint32_t)y * FRAME_WIDTH + (uint32_t)x) * 3U;
    buff[idx] = value;
    buff[idx + 1U] = value;
    buff[idx + 2U] = value;
}

static void draw_filled_rect_bw(uint8_t *buff, int x, int y, int w, int h, uint8_t value) {
    int py;
    int px;

    for (py = y; py < (y + h); py++) {
        for (px = x; px < (x + w); px++) {
            set_pixel_bw(buff, px, py, value);
        }
    }
}

typedef struct {
    char c;
    uint8_t bitmap[GLYPH_H];
} glyph_t;

static const glyph_t g_glyph_lut[] = {
    { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
    { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } },
    { '3', { 0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E } },
    { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } },
    { '5', { 0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E } },
    { '6', { 0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
    { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
    { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } },
    { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E } },
    { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
    { 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } },
    { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
    { ' ', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
};

static const uint8_t *find_glyph(char c) {
    uint32_t i;

    for (i = 0; i < (sizeof(g_glyph_lut) / sizeof(g_glyph_lut[0])); i++) {
        if (g_glyph_lut[i].c == c) {
            return g_glyph_lut[i].bitmap;
        }
    }

    return g_glyph_lut[sizeof(g_glyph_lut) / sizeof(g_glyph_lut[0]) - 1].bitmap;
}

static void draw_bitmap(uint8_t *buff, int x, int y, const uint8_t *bitmap) {
    int row, col, sx, sy;

    for (row = 0; row < GLYPH_H; row++) {
        for (col = 0; col < GLYPH_W; col++) {
            if (((bitmap[row] >> (GLYPH_W - 1 - col)) & 0x1U) == 0U) {
                continue;
            }
            for (sy = 0; sy < GLYPH_SCALE; sy++) {
                for (sx = 0; sx < GLYPH_SCALE; sx++) {
                    set_pixel_bw(buff, x + col * GLYPH_SCALE + sx, y + row * GLYPH_SCALE + sy, 255);
                }
            }
        }
    }
}

static void draw_fps_overlay(uint8_t *buff, uint32_t fps) {
    const int overlay_x = 8;
    const int overlay_y = ACTIVE_HEIGHT + 6;
    const int overlay_w = 100;
    const int overlay_h = 20;
    char text[] = "000 FPS";
    int x = overlay_x + 4;
    int y = overlay_y + 2;
    int glyph_step = GLYPH_W * GLYPH_SCALE + GLYPH_SPACING;
    int i;

    if (fps > 999U) {
        fps = 999U;
    }

    text[0] = (char)('0' + ((fps / 100U) % 10U));
    text[1] = (char)('0' + ((fps / 10U) % 10U));
    text[2] = (char)('0' + (fps % 10U));

    draw_filled_rect_bw(buff, overlay_x, overlay_y, overlay_w, overlay_h, 0);

    for (i = 0; i < 7; i++) {
        draw_bitmap(buff, x + i * glyph_step, y, find_glyph(text[i]));
    }
}

/* ----------------------------------------------------------------------------- */

int app() {
    ll_img_sensor_vd1943_ctx_t vd1943_ll_ctx;
    img_sensor_ctx_t vd1943;
    img_sensor_hw_config_t vd1943_hw_config;
    img_sensor_io_t io_ctrl;
    ll_img_sensor_stream_id_t stream_img;
    ll_img_sensor_stream_capabilities_t stream_capabilities;
    ll_img_sensor_stream_ctrl_t stream_ctrl;
    ll_img_sensor_vd1943_ctrl_shutter_mode_t shutter_mode_config;
    ll_img_sensor_selection_t selection_config;
    ll_img_sensor_expo_gain_t expo_config;
    app_utils_dcmipp_conf_t dcmipp_conf;
    app_utils_screen_conf_t screen_conf;
    img_sensor_error_t error = IMG_SENSOR_ERROR_NONE;
    ll_img_sensor_vd1943_ctrl_fw_error_t fw_error;
    uint32_t frame_counter_prev = 0;
    uint32_t frame_counter_curr = 0;
    uint32_t frame_counter_pipe = 0U;
    uint32_t fps = 0;
    uint32_t fps_displayed = UINT32_MAX;
    uint32_t last_tick_ms = 0;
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

    // This example makes use of one single image stream : GS stream at max FPS
    stream_img = (ll_img_sensor_stream_id_t){ .id = 0, .type = LL_IMG_SENSOR_STREAM_TYPE_IMG };

    // vd1943 initialization
    error = vd1943.init(&vd1943, &vd1943_hw_config, &io_ctrl);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure in global shutter mode
    shutter_mode_config = (ll_img_sensor_vd1943_ctrl_shutter_mode_t){ .stream_id = stream_img, .type = VD1943_GLOBAL_SHUTTER };
    error = vd1943.set_ctrl(&vd1943, LL_IMG_SENSOR_CTRL_SHUTTER_MODE, &shutter_mode_config);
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
    error = vd1943.set_selection(&vd1943, stream_img, selection_config);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure pixel depth to 8 bpp and configure stream (datatype) accordingly
    error = vd1943.set_pixel_depth(&vd1943, stream_img, IMG_SENSOR_PIXEL_DEPTH_8);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    stream_ctrl = (ll_img_sensor_stream_ctrl_t){ .enable = true, .virtual_channel = 0, .data_type = 0x2A };
    error = vd1943.set_stream_ctrl(&vd1943, stream_img, stream_ctrl);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Given Shutter mode, frame size and pixel depth, set the maximum frame rate by configuring timings to minimum supported value
    error = vd1943.get_stream_capabilities(&vd1943, stream_img, &stream_capabilities);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    error = vd1943.set_line_length(&vd1943, stream_img, stream_capabilities.line_length.min);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    error = vd1943.set_frame_length(&vd1943, stream_img, stream_capabilities.frame_length.min);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Configure Exposure and Gain (Again = 2x, Dgain = 1x)
    expo_config = (ll_img_sensor_expo_gain_t){
        .mode = IMG_SENSOR_EXPOSURE_MODE_MANUAL,
        .config.manual = {
            .exposure_time = 400,
            .gain_analog = 0x08,
            .gain_digital = 0x100,
        },
    };
    error = vd1943.set_exposure(&vd1943, stream_img, expo_config);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    // Extract Sensor settings and configure DCMIPP / Screen accordingly
    ret = app_utils_img_sensor_extract_dcmipp_conf_advance(&vd1943, stream_img, (uint32_t *)buff_display, &dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }

    /* Override the DCMIPP pipe output size: the sensor delivers
     * SENSOR_WIDTH x SENSOR_HEIGHT but we want FRAME_WIDTH x ACTIVE_HEIGHT
     * in the framebuffer. */
    dcmipp_conf.pipe[0].output_width = SENSOR_WIDTH / 3U;
    dcmipp_conf.pipe[0].output_height = SENSOR_HEIGHT / 3U;
    dcmipp_conf.pipe[0].line_stride = 0;

    ret = app_utils_apply_dcmipp_conf(&dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }

    ret = app_utils_img_sensor_extract_screen_conf_advance(&vd1943, stream_img, (uint32_t *)buff_display, &screen_conf);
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
    error = vd1943.start(&vd1943);
    if (error != IMG_SENSOR_ERROR_NONE) {
        error = vd1943.get_ctrl(&vd1943, LL_IMG_SENSOR_CTRL_FW_ERROR, &fw_error);
        if (error != IMG_SENSOR_ERROR_NONE) {
            handle_error();
        }
    }

    frame_counter_pipe = dcmipp_conf.pipe[0].pipe;
    if (HAL_DCMIPP_PIPE_SetFrameCounterConfig(&hdcmipp, frame_counter_pipe) != HAL_OK) {
        handle_error();
    }
    if (HAL_DCMIPP_PIPE_ResetFrameCounter(&hdcmipp, frame_counter_pipe) != HAL_OK) {
        handle_error();
    }
    if (HAL_DCMIPP_PIPE_ReadFrameCounter(&hdcmipp, frame_counter_pipe, &frame_counter_prev) != HAL_OK) {
        handle_error();
    }
    last_tick_ms = HAL_GetTick();

    while (1) {
        uint32_t now_ms = HAL_GetTick();
        uint32_t dt_ms = now_ms - last_tick_ms;

        if (dt_ms >= 1000U) {
            if (HAL_DCMIPP_PIPE_ReadFrameCounter(&hdcmipp, frame_counter_pipe, &frame_counter_curr) == HAL_OK) {
                uint32_t frame_delta = frame_counter_curr - frame_counter_prev;
                fps = (frame_delta * 1000U + (dt_ms / 2U)) / dt_ms;
                frame_counter_prev = frame_counter_curr;
            }
            last_tick_ms = now_ms;
        }

        if (fps != fps_displayed) {
            draw_fps_overlay((uint8_t *)buff_display, fps);
            fps_displayed = fps;
        }
        HAL_Delay(10);
    }

    return 0;
}

/**
 ******************************************************************************
 * @file    stream_vd56g3_of.c
 * @author  IMD Software Team
 * @brief   VD56G3 streaming with ISP and Optical-Flow overlay.
 *
 *          Combines the RGB image stream with VD56G3 Optical-Flow descriptors.
 *          Enables the OF data stream and renders motion vectors on the
 *          display. Full variant with ISP integration (AE/AWB) and graphical OF
 *          rendering.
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
#include "img_sensor_type.h"
#include "interface_device_is.h"
#include "interface_platform.h"
#include "isp_api.h"
#include "ll_img_sensor.h"
#include "main.h"
#include "vd56g3.h"
#include "vd66gy/vd66gy_cam6gy_084vis.h"

#define FRAME_WIDTH       640
#define FRAME_HEIGHT      480
#define FRAME_BUFFER_SIZE (FRAME_WIDTH * FRAME_HEIGHT * 3)
#define OF_DESC_COUNT     2048u

#define PIXEL_IDX(x, y, width) ((y) * (width) * 3 + (x) * 3)

extern I2C_HandleTypeDef hi2c1;
extern DCMIPP_HandleTypeDef hdcmipp;
ISP_HandleTypeDef hIsp;

__attribute__((aligned(32))) __attribute__((section(".psram_section"))) volatile uint8_t buff_csi[FRAME_BUFFER_SIZE];
__attribute__((aligned(32))) __attribute__((
    section(".psram_section"))) volatile uint8_t buff_csi_of[sizeof(img_sensor_vd56g3_of_descriptor_t) * OF_DESC_COUNT];

void draw_scaled_point_4x(uint8_t *buff_csi, uint32_t frame_width, uint32_t frame_height, int x, int y) {
    int x_start = (x < 0) ? 0 : x;
    int y_start = (y < 0) ? 0 : y;
    int x_end = x + 4;
    int y_end = y + 4;

    if (x_end > (int)frame_width) {
        x_end = (int)frame_width;
    }
    if (y_end > (int)frame_height) {
        y_end = (int)frame_height;
    }

    for (int py = y_start; py < y_end; ++py) {
        uint32_t idx = PIXEL_IDX(x_start, py, frame_width);
        for (int px = x_start; px < x_end; ++px) {
            (void)px;
            buff_csi[idx] = 255;
            buff_csi[idx + 1] = 255;
            buff_csi[idx + 2] = 255;
            idx += 3;
        }
    }
}

static inline void set_pixel_rgb(uint8_t *buff, uint32_t frame_width, uint32_t frame_height, int x, int y, uint8_t r,
                                 uint8_t g, uint8_t b) {
    if ((unsigned int)x >= frame_width || (unsigned int)y >= frame_height) {
        return;
    }

    uint32_t idx = PIXEL_IDX(x, y, frame_width);
    buff[idx] = r;
    buff[idx + 1] = g;
    buff[idx + 2] = b;
}

static void draw_line(uint8_t *buff, uint32_t frame_width, uint32_t frame_height, int x0, int y0, int x1, int y1,
                      uint8_t r, uint8_t g, uint8_t b) {
    int dx = abs(x1 - x0);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;
    bool horizontal_major = (dx >= -dy);

    while (1) {
        for (int offset = -2; offset <= 2; ++offset) {
            if (horizontal_major) {
                set_pixel_rgb(buff, frame_width, frame_height, x0, y0 + offset, r, g, b);
            } else {
                set_pixel_rgb(buff, frame_width, frame_height, x0 + offset, y0, r, g, b);
            }
        }

        if (x0 == x1 && y0 == y1) {
            break;
        }

        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

static void hsv_to_rgb(float h, uint8_t *pr, uint8_t *pg, uint8_t *pb) {
    h = fmodf(h, 360.0f);
    if (h < 0.0f) {
        h += 360.0f;
    }

    float scaled_h = h / 60.0f;
    int sector = (int)scaled_h;
    float frac = scaled_h - (float)sector;
    float q = 1.0f - frac;

    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;

    switch (sector) {
    case 0:
        r = 1.0f;
        g = frac;
        break;
    case 1:
        r = q;
        g = 1.0f;
        break;
    case 2:
        g = 1.0f;
        b = frac;
        break;
    case 3:
        g = q;
        b = 1.0f;
        break;
    case 4:
        r = frac;
        b = 1.0f;
        break;
    default:
        r = 1.0f;
        b = q;
        break;
    }

    *pr = (uint8_t)(r * 255.0f + 0.5f);
    *pg = (uint8_t)(g * 255.0f + 0.5f);
    *pb = (uint8_t)(b * 255.0f + 0.5f);
}

void draw_arrow(uint8_t *buff_csi, uint32_t frame_width, uint32_t frame_height, int x, int y, int dx, int dy) {
    float scaled_dx = (float)dx * 2.0f;
    float scaled_dy = (float)dy * 2.0f;
    float len_sq = scaled_dx * scaled_dx + scaled_dy * scaled_dy;

    if (len_sq < 1.0f) {
        return;
    }

    float len = sqrtf(len_sq);

    float angle = atan2f(scaled_dy, scaled_dx);
    float hue = (angle + (float)M_PI) * (180.0f / (float)M_PI);

    uint8_t R, G, B;
    hsv_to_rgb(hue, &R, &G, &B);

    int x1 = x + (int)lroundf(scaled_dx);
    int y1 = y + (int)lroundf(scaled_dy);
    draw_line(buff_csi, frame_width, frame_height, x, y, x1, y1, R, G, B);

    float head_len = fmaxf(5.0f, len * 0.2f);
    float ux = scaled_dx / len;
    float uy = scaled_dy / len;
    float head_angle = 0.5f;
    float sin_a = sinf(head_angle);
    float cos_a = cosf(head_angle);

    float vx1 = cos_a * ux - sin_a * uy;
    float vy1 = sin_a * ux + cos_a * uy;
    float vx2 = cos_a * ux + sin_a * uy;
    float vy2 = -sin_a * ux + cos_a * uy;

    int hx1 = (int)lroundf(x1 - vx1 * head_len);
    int hy1 = (int)lroundf(y1 - vy1 * head_len);
    int hx2 = (int)lroundf(x1 - vx2 * head_len);
    int hy2 = (int)lroundf(y1 - vy2 * head_len);

    draw_line(buff_csi, frame_width, frame_height, x1, y1, hx1, hy1, R, G, B);
    draw_line(buff_csi, frame_width, frame_height, x1, y1, hx2, hy2, R, G, B);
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
    uint32_t frame_length;
    uint32_t fps;
    bool rounded;
    ll_img_sensor_vd56g3_ctrl_optical_flow_t of_ctrls;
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
    stream_of = (ll_img_sensor_stream_id_t){ .id = 0, .type = LL_IMG_SENSOR_STREAM_TYPE_OF };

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

    // Align ISP settings with Sensor settings
    if (!isp_iq_params.AECAlgo.enable) {
        expo_config.mode = IMG_SENSOR_EXPOSURE_MODE_AUTO;
        error = vd56g3.set_exposure(&vd56g3, stream_img, expo_config);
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
    error = vd56g3.start(&vd56g3);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    while (1) {
        isp_error = ISP_BackgroundProcess(&hIsp);
        if (isp_error != ISP_OK) {
            handle_error();
        }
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

            // Draw optical flow
            if (desc.dx == 0 && desc.dy == 0) {
                draw_scaled_point_4x((uint8_t *)buff_csi, FRAME_WIDTH, FRAME_HEIGHT, desc.x, desc.y);
            } else {
                draw_arrow((uint8_t *)buff_csi, FRAME_WIDTH, FRAME_HEIGHT, desc.x, desc.y, desc.dx, desc.dy);
            }
        }

        // clean of buffer after processing
        memset((void *)buff_csi_of, 0, sizeof(buff_csi_of));
    }

    return 0;
}

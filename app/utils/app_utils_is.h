/**
 ******************************************************************************
 * @file    app_utils_is.h
 * @author  IMD Software Team
 * @brief   Common helpers of the streaming applications: DCMIPP and display
 *          configuration from the image sensor settings.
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

#ifndef APP_UTILS_IS_H
#define APP_UTILS_IS_H

#include <stdbool.h>
#include "ll_img_sensor.h"

typedef struct {
    bool enable;
    uint32_t pipe;                // DCMIPP_PIPE0..2
    uint32_t virtual_channel;     // 0..3
    uint8_t data_type;            // MIPI CSI-2 data type (ex: 0x2A RAW8, 0x2B RAW10, 0x12 embedded)
    uint32_t data_type_format;    // DCMIPP_CSI_DT_BPPx
    uint32_t frame_sampling_rate; // DCMIPP_FRAME_RATE_*
    uint32_t line_stride;         // bytes, multiple of 16
    uint32_t pixel_packer_format; // DCMIPP_PIXEL_PACKER_FORMAT_*
    uint32_t frame_buffer_address;

    /* Optional: output image size for this pipe (after downsize/crop). When 0, defaults to full frame. */
    uint32_t output_width;
    uint32_t output_height;

    /* Optional: source frame size feeding this pipe (one per VC/stream).
     * Used by downsize/crop math in apply_dcmipp_conf. When 0, falls back to
     * the top-level conf->frame_width/height (single-stream legacy mode). */
    uint32_t input_width;
    uint32_t input_height;

    bool disable_share; // useful for PIPE2 when you want it independent from PIPE1

    bool enable_demosaic;
    uint32_t rawbayer_type; // DCMIPP_RAWBAYER_*
} app_utils_dcmipp_pipe_conf_t;

typedef struct {
    uint32_t phy_bitrate;  // DCMIPP_CSI_PHY_BT_*
    uint32_t lane_mapping; // DCMIPP_CSI_*_DATA_LANES
    uint32_t lane_number;  // DCMIPP_CSI_*_DATA_LANE
} app_utils_csi_conf_t;

typedef struct {
    app_utils_csi_conf_t csi;
    uint32_t frame_width;
    uint32_t frame_height;
    app_utils_dcmipp_pipe_conf_t pipe[3];
} app_utils_dcmipp_conf_t;


typedef struct {
    bool enable;
    uint32_t x_offset;
    uint32_t y_offset;
    uint32_t width;
    uint32_t height;
    uint32_t pixel_format;
    uint32_t *framebuffer_address;
} app_utils_screen_layer_conf_t;

typedef struct {
    uint32_t width;
    uint32_t height;
    app_utils_screen_layer_conf_t layer[2];
} app_utils_screen_conf_t;


void handle_error(void);

// Extract DCMIPP configuration from an img_sensor context for the first image stream enable.
int app_utils_img_sensor_extract_dcmipp_conf(img_sensor_ctx_t *ctx,
                                             uint32_t *frame_buffer_address, app_utils_dcmipp_conf_t *out_conf);

// Extract DCMIPP configuration from an img_sensor context for a given stream.
int app_utils_img_sensor_extract_dcmipp_conf_advance(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                             uint32_t *frame_buffer_address, app_utils_dcmipp_conf_t *out_conf);

/* Per-pipe explicit mapping: which sensor stream feeds which DCMIPP pipe,
 * and where to DMA the frames. A NULL frame_buffer_address disables the
 * corresponding pipe (the stream_id field is then ignored). */
typedef struct {
    ll_img_sensor_stream_id_t stream_id;
    uint32_t *frame_buffer_address;
} app_utils_pipe_stream_mapping_t;

/* Extract DCMIPP configuration with EXPLICIT per-pipe routing.
 *
 *   pipe0_mapping -> DCMIPP_PIPE0 (typically ISL / dump pipe, accepts any DT)
 *   pipe1_mapping -> DCMIPP_PIPE1 (pixel pipe, DT must match pixel depth)
 *   pipe2_mapping -> DCMIPP_PIPE2 (pixel pipe, DT must match pixel depth)
 *
 * For each mapping:
 *   - frame_buffer_address == NULL : pipe disabled (stream_id ignored)
 *   - otherwise: the referenced sensor stream must be enabled
 *
 * Returns 0 on success, -1 if no pipe is enabled, if a referenced stream is
 * disabled / mismatched, or if any sensor query fails. */
int app_utils_img_sensor_extract_dcmipp_conf_multi(img_sensor_ctx_t *ctx,
                                                   app_utils_pipe_stream_mapping_t pipe0_mapping,
                                                   app_utils_pipe_stream_mapping_t pipe1_mapping,
                                                   app_utils_pipe_stream_mapping_t pipe2_mapping,
                                                   app_utils_dcmipp_conf_t *out_conf);

// Apply a previously built DCMIPP configuration (CSI init + pipe start).
int app_utils_apply_dcmipp_conf(const app_utils_dcmipp_conf_t *conf);


// Extract LTDC screen configuration from an img_sensor context for the first image stream enable.
int app_utils_img_sensor_extract_screen_conf(img_sensor_ctx_t *ctx, uint32_t *framebuffer_address, app_utils_screen_conf_t *out_conf);

// Extract LTDC screen configuration from an img_sensor context for a given stream.
int app_utils_img_sensor_extract_screen_conf_advance(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                             uint32_t *framebuffer_address, app_utils_screen_conf_t *out_conf);

/* Extract LTDC screen configuration for TWO streams displayed side-by-side.
 *   layer[0] = left stream  (x_offset = 0)
 *   layer[1] = right stream (x_offset = left.width)
 * Total screen width  = left.width + right.width
 * Total screen height = max(left.height, right.height) */
int app_utils_img_sensor_extract_screen_conf_dual(img_sensor_ctx_t *ctx,
                                                  ll_img_sensor_stream_id_t left_stream_id,
                                                  uint32_t *left_framebuffer_address,
                                                  ll_img_sensor_stream_id_t right_stream_id,
                                                  uint32_t *right_framebuffer_address,
                                                  app_utils_screen_conf_t *out_conf);

// Apply a previously built screen configuration (LTDC init + layer start).
int app_utils_screen_apply_conf(const app_utils_screen_conf_t *conf);


#endif // APP_UTILS_IS_H

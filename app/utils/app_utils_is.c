/**
 ******************************************************************************
 * @file    app_utils_is.c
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

#include "app_utils_is.h"
#include "img_sensor_type.h"
#include "interface_platform.h"
#include "ll_img_sensor.h"
#include "main.h"
#include "stm32n6xx_hal_dcmipp.h"
#include <stdint.h>

static uint32_t app_utils_map_vc(uint32_t vc) {
    switch (vc) {
    case 0:
        return DCMIPP_VIRTUAL_CHANNEL0;
    case 1:
        return DCMIPP_VIRTUAL_CHANNEL1;
    case 2:
        return DCMIPP_VIRTUAL_CHANNEL2;
    case 3:
        return DCMIPP_VIRTUAL_CHANNEL3;
    default:
        return DCMIPP_VIRTUAL_CHANNEL0;
    }
}

static int app_utils_compute_csi_conf_from_hw_config(const img_sensor_hw_config_t *hw_config,
                                                     app_utils_csi_conf_t *out) {
    if (!hw_config || !out) {
        return -1;
    }

    uint32_t truncated_csi_bitrate =
        ((((hw_config->mipi.bitrate / 1000000U) / hw_config->mipi.lane_count) + 25U) / 50U) * 50U;

    switch (hw_config->mipi.lane_count) {
    case 1:
        out->lane_number = DCMIPP_CSI_ONE_DATA_LANE;
        break;
    case 2:
        out->lane_number = DCMIPP_CSI_TWO_DATA_LANES;
        break;
    default:
        return -1;
    }

    switch (truncated_csi_bitrate) {
    case 400:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_400;
        break;
    case 450:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_450;
        break;
    case 500:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_500;
        break;
    case 550:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_550;
        break;
    case 600:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_600;
        break;
    case 650:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_650;
        break;
    case 700:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_700;
        break;
    case 750:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_750;
        break;
    case 800:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_800;
        break;
    case 850:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_850;
        break;
    case 900:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_900;
        break;
    case 950:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_950;
        break;
    case 1000:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_1000;
        break;
    case 1050:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_1050;
        break;
    case 1100:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_1100;
        break;
    case 1150:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_1150;
        break;
    case 1200:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_1200;
        break;
    case 1250:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_1250;
        break;
    case 1300:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_1300;
        break;
    case 1350:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_1350;
        break;
    case 1400:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_1400;
        break;
    case 1450:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_1450;
        break;
    case 1500:
        out->phy_bitrate = DCMIPP_CSI_PHY_BT_1500;
        break;
    default:
        return -1;
    }

    out->lane_mapping = DCMIPP_CSI_PHYSICAL_DATA_LANES;
    return 0;
}

static uint32_t app_utils_bpp_format_from_pixel_depth(img_sensor_pixel_depth_t pixel_depth) {
    switch (pixel_depth) {
    case IMG_SENSOR_PIXEL_DEPTH_8:
        return DCMIPP_CSI_DT_BPP8;
    case IMG_SENSOR_PIXEL_DEPTH_10:
        return DCMIPP_CSI_DT_BPP10;
    case IMG_SENSOR_PIXEL_DEPTH_12:
        return DCMIPP_CSI_DT_BPP12;
    case IMG_SENSOR_PIXEL_DEPTH_14:
        return DCMIPP_CSI_DT_BPP14;
    case IMG_SENSOR_PIXEL_DEPTH_16:
        return DCMIPP_CSI_DT_BPP16;
    default:
        return DCMIPP_CSI_DT_BPP8;
    }
}

/* Map pixel depth to the expected MIPI CSI-2 RAW data type code */
static uint8_t app_utils_expected_mipi_dt(img_sensor_pixel_depth_t depth) {
    switch (depth) {
    case IMG_SENSOR_PIXEL_DEPTH_8:
        return 0x2A; /* RAW8  */
    case IMG_SENSOR_PIXEL_DEPTH_10:
        return 0x2B; /* RAW10 */
    case IMG_SENSOR_PIXEL_DEPTH_12:
        return 0x2C; /* RAW12 */
    case IMG_SENSOR_PIXEL_DEPTH_14:
        return 0x2D; /* RAW14 */
    default:
        return 0x2A;
    }
}

static uint32_t app_utils_bytes_per_pixel_from_packer(uint32_t pixel_packer_format) {
    switch (pixel_packer_format) {
    case DCMIPP_PIXEL_PACKER_FORMAT_MONO_Y8_G8_1:
        return 1U;
    case DCMIPP_PIXEL_PACKER_FORMAT_RGB888_YUV444_1:
        return 3U;
    default:
        return 1U;
    }
}

static uint32_t app_utils_align16(uint32_t value) {
    return (value + 15U) & ~15U;
}

extern DCMIPP_HandleTypeDef hdcmipp;
extern LTDC_HandleTypeDef hltdc;

void handle_error(void) {
    while (1)
        ;
}

int app_utils_img_sensor_extract_dcmipp_conf_advance(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                                     uint32_t *frame_buffer_address, app_utils_dcmipp_conf_t *out_conf);

/* Fill ONE app_utils_dcmipp_pipe_conf_t from a sensor stream.
 *
 * The stream MUST be enabled (the caller is expected to have checked this).
 * The pipe entry is overwritten and its `enable` field set to true on success.
 * `target_pipe` must be DCMIPP_PIPE0 (ISL/data), DCMIPP_PIPE1 or DCMIPP_PIPE2 (IMG).
 * Returns 0 on success, -1 on failure. */
static int app_utils_fill_pipe_from_stream(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                           uint32_t target_pipe, uint32_t *frame_buffer_address,
                                           app_utils_dcmipp_pipe_conf_t *out_pipe) {
    img_sensor_error_t img_error;
    ll_img_sensor_stream_ctrl_t stream_ctrl;
    ll_img_sensor_stream_capabilities_t stream_capabilities;
    img_sensor_pixel_depth_t pixel_depth;
    img_sensor_pixel_pattern_t pixel_pattern;
    ll_img_sensor_selection_t selection;

    if (!ctx || !out_pipe) {
        return -1;
    }

    img_error = ctx->get_stream_ctrl(ctx, stream_id, &stream_ctrl);
    if (img_error != IMG_SENSOR_ERROR_NONE) {
        return -1;
    }
    if (!stream_ctrl.enable) {
        return -1;
    }

    img_error = ctx->get_stream_capabilities(ctx, stream_id, &stream_capabilities);
    if (img_error != IMG_SENSOR_ERROR_NONE) {
        return -1;
    }
    img_error = ctx->get_pixel_depth(ctx, stream_id, &pixel_depth);
    if (img_error != IMG_SENSOR_ERROR_NONE) {
        return -1;
    }
    img_error = ctx->get_pixel_pattern(ctx, stream_id, &pixel_pattern);
    if (img_error != IMG_SENSOR_ERROR_NONE) {
        return -1;
    }
    img_error = ctx->get_selection(ctx, stream_id, &selection);
    if (img_error != IMG_SENSOR_ERROR_NONE) {
        return -1;
    }

    uint32_t native_width = selection.x_end - selection.x_start + 1U;
    uint32_t native_height = selection.y_end - selection.y_start + 1U;
    uint32_t binning_coeff = BINNING_TO_COEFF(selection.binning);
    uint32_t subsampling_coeff = SUBSAMPLING_TO_COEFF(selection.subsampling);
    if (binning_coeff == 0U) {
        binning_coeff = 1U;
    }
    if (subsampling_coeff == 0U) {
        subsampling_coeff = 1U;
    }
    uint32_t frame_width = (native_width / binning_coeff) / subsampling_coeff;
    uint32_t frame_height = (native_height / binning_coeff) / subsampling_coeff;

    uint32_t pixel_packer;
    bool enable_demosaic = false;
    uint32_t rawbayer = 0U;

    switch (pixel_pattern) {
    case IMG_SENSOR_PIXEL_PATTERN_MONO:
    case IMG_SENSOR_PIXEL_PATTERN_IR:
        pixel_packer = DCMIPP_PIXEL_PACKER_FORMAT_MONO_Y8_G8_1;
        enable_demosaic = false;
        break;
    case IMG_SENSOR_PIXEL_PATTERN_RGGB:
    case IMG_SENSOR_PIXEL_PATTERN_GRBG:
    case IMG_SENSOR_PIXEL_PATTERN_GBRG:
    case IMG_SENSOR_PIXEL_PATTERN_BGGR:
        pixel_packer = DCMIPP_PIXEL_PACKER_FORMAT_RGB888_YUV444_1;
        enable_demosaic = true;
        switch (pixel_pattern) {
        case IMG_SENSOR_PIXEL_PATTERN_RGGB:
            rawbayer = DCMIPP_RAWBAYER_RGGB;
            break;
        case IMG_SENSOR_PIXEL_PATTERN_GRBG:
            rawbayer = DCMIPP_RAWBAYER_GRBG;
            break;
        case IMG_SENSOR_PIXEL_PATTERN_GBRG:
            rawbayer = DCMIPP_RAWBAYER_GBRG;
            break;
        case IMG_SENSOR_PIXEL_PATTERN_BGGR:
            rawbayer = DCMIPP_RAWBAYER_BGGR;
            break;
        default:
            return -1;
        }
        break;
    default:
        return -1;
    }

    /* PIPE1/PIPE2 (pixel pipes) require the MIPI DT to match the pixel depth.
     * PIPE0 (dump/ISL pipe) accepts any DT (e.g. embedded data 0x12). */
    if ((target_pipe == DCMIPP_PIPE1) || (target_pipe == DCMIPP_PIPE2)) {
        uint8_t expected_dt = app_utils_expected_mipi_dt(pixel_depth);
        if (stream_ctrl.data_type != expected_dt) {
            return -1;
        }
    } else if (target_pipe == DCMIPP_PIPE0) {
        /* PIPE0: keep MONO packer (1 byte/pixel) so the byte count matches
         * the CSI payload regardless of DT. Demosaic is meaningless here. */
        pixel_packer = DCMIPP_PIXEL_PACKER_FORMAT_MONO_Y8_G8_1;
        enable_demosaic = false;
        rawbayer = 0U;
    } else {
        return -1;
    }

    uint32_t bytes_per_pixel = app_utils_bytes_per_pixel_from_packer(pixel_packer);
    uint32_t line_stride = app_utils_align16(frame_width * bytes_per_pixel);

    out_pipe->enable = true;
    out_pipe->pipe = target_pipe;
    out_pipe->virtual_channel = stream_ctrl.virtual_channel;
    out_pipe->data_type = stream_ctrl.data_type;
    out_pipe->data_type_format = app_utils_bpp_format_from_pixel_depth(pixel_depth);
    out_pipe->frame_sampling_rate = DCMIPP_FRAME_RATE_ALL;
    out_pipe->line_stride = line_stride;
    out_pipe->pixel_packer_format = pixel_packer;
    out_pipe->frame_buffer_address = (uint32_t)frame_buffer_address;
    out_pipe->input_width = frame_width;
    out_pipe->input_height = frame_height;
    out_pipe->output_width = frame_width;
    out_pipe->output_height = frame_height;
    out_pipe->disable_share = (target_pipe == DCMIPP_PIPE2);
    out_pipe->enable_demosaic = enable_demosaic;
    out_pipe->rawbayer_type = rawbayer;

    return 0;
}

int app_utils_img_sensor_extract_dcmipp_conf(img_sensor_ctx_t *ctx, uint32_t *frame_buffer_address,
                                             app_utils_dcmipp_conf_t *out_conf) {

    if (!ctx || !out_conf) {
        return -1;
    }

    ll_img_sensor_stream_id_t stream_id;
    img_sensor_error_t error;
    ll_img_sensor_stream_ctrl_t stream_ctrl;
    ll_img_sensor_capabilities_t capabilities;
    bool stream_found = false;

    error = ctx->get_capabilities(ctx, &capabilities);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return -1;
    }

    // Find the first enabled stream
    for (int i = 0; i < capabilities.total_streams; i++) {
        stream_id = capabilities.stream[i];
        if (stream_id.type != LL_IMG_SENSOR_STREAM_TYPE_IMG) {
            continue; // Skip non-image streams
        }
        error = ctx->get_stream_ctrl(ctx, stream_id, &stream_ctrl);
        if (error != IMG_SENSOR_ERROR_NONE) {
            return -1;
        }
        if (stream_ctrl.enable) {
            stream_found = true;
            break;
        }
    }
    if (!stream_found) {
        return -1; // No enabled image stream found
    }

    return app_utils_img_sensor_extract_dcmipp_conf_advance(ctx, stream_id, frame_buffer_address, out_conf);
}

int app_utils_img_sensor_extract_dcmipp_conf_advance(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                                     uint32_t *frame_buffer_address,
                                                     app_utils_dcmipp_conf_t *out_conf) {

    if (!ctx || !out_conf) {
        return -1;
    }

    memset(out_conf, 0, sizeof(*out_conf));

    if (app_utils_compute_csi_conf_from_hw_config(&ctx->hw_config, &out_conf->csi) != 0) {
        return -1;
    }

    uint32_t target_pipe;
    switch (stream_id.type) {
    case LL_IMG_SENSOR_STREAM_TYPE_IMG:
        target_pipe = DCMIPP_PIPE1;
        break;
    case LL_IMG_SENSOR_STREAM_TYPE_ISL:
    case LL_IMG_SENSOR_STREAM_TYPE_OF:
        /* Single-stream legacy entry point: data pipes not auto-configured. */
        return -1;
    default:
        return -1;
    }

    if (app_utils_fill_pipe_from_stream(ctx, stream_id, target_pipe, frame_buffer_address, &out_conf->pipe[0]) != 0) {
        return -1;
    }

    /* Top-level frame size mirrors the (single) primary pipe for backward
     * compatibility with callers that read out_conf->frame_width/height. */
    out_conf->frame_width = out_conf->pipe[0].input_width;
    out_conf->frame_height = out_conf->pipe[0].input_height;

    return 0;
}

int app_utils_img_sensor_extract_dcmipp_conf_multi(img_sensor_ctx_t *ctx, app_utils_pipe_stream_mapping_t pipe0_mapping,
                                                   app_utils_pipe_stream_mapping_t pipe1_mapping,
                                                   app_utils_pipe_stream_mapping_t pipe2_mapping,
                                                   app_utils_dcmipp_conf_t *out_conf) {
    if (!ctx || !out_conf) {
        return -1;
    }

    memset(out_conf, 0, sizeof(*out_conf));

    if (app_utils_compute_csi_conf_from_hw_config(&ctx->hw_config, &out_conf->csi) != 0) {
        return -1;
    }

    /* Walk the three explicit pipe mappings in order PIPE0 -> PIPE1 -> PIPE2. */
    const struct {
        uint32_t target_pipe;
        uint32_t pipe_idx;
        app_utils_pipe_stream_mapping_t mapping;
    } slots[3] = {
        { DCMIPP_PIPE0, 0U, pipe0_mapping },
        { DCMIPP_PIPE1, 1U, pipe1_mapping },
        { DCMIPP_PIPE2, 2U, pipe2_mapping },
    };

    int primary_pipe_idx = -1;

    for (uint32_t s = 0; s < 3U; s++) {
        if (slots[s].mapping.frame_buffer_address == NULL) {
            continue; /* pipe disabled */
        }

        if (app_utils_fill_pipe_from_stream(ctx, slots[s].mapping.stream_id, slots[s].target_pipe,
                                            slots[s].mapping.frame_buffer_address,
                                            &out_conf->pipe[slots[s].pipe_idx]) != 0) {
            return -1;
        }

        if (primary_pipe_idx < 0) {
            primary_pipe_idx = (int)slots[s].pipe_idx;
        }
    }

    if (primary_pipe_idx < 0) {
        return -1; /* no pipe enabled */
    }

    /* Top-level frame size mirrors the first enabled pipe (for legacy code
     * paths in apply_dcmipp_conf that fall back to it when a pipe leaves
     * input_width/height at 0 -- not the case here since the helper always
     * sets them). */
    out_conf->frame_width = out_conf->pipe[primary_pipe_idx].input_width;
    out_conf->frame_height = out_conf->pipe[primary_pipe_idx].input_height;

    return 0;
}

int app_utils_apply_dcmipp_conf(const app_utils_dcmipp_conf_t *conf) {
    if (!conf) {
        return -1;
    }

    if ((conf->frame_width == 0U) || (conf->frame_height == 0U)) {
        return -1;
    }

    DCMIPP_CSI_ConfTypeDef pCSI_Config = { 0 };
    DCMIPP_CSI_PIPE_ConfTypeDef pCSI_PipeConfig = { 0 };
    DCMIPP_PipeConfTypeDef pPipeConfig = { 0 };

    hdcmipp.Instance = DCMIPP;
    if (HAL_DCMIPP_Init(&hdcmipp) != HAL_OK) {
        return -1;
    }

    bool pipe2_enabled = false;
    for (uint32_t i = 0; i < 3; i++) {
        if (conf->pipe[i].enable && (conf->pipe[i].pipe == DCMIPP_PIPE2)) {
            pipe2_enabled = true;
        }
    }
    if (dcmipp_ipplug_config(pipe2_enabled) != INTERFACE_PLATFORM_OK) {
        return -1;
    }

    pCSI_Config.NumberOfLanes = conf->csi.lane_number;
    pCSI_Config.DataLaneMapping = conf->csi.lane_mapping;
    pCSI_Config.PHYBitrate = conf->csi.phy_bitrate;
    if (HAL_DCMIPP_CSI_SetConfig(&hdcmipp, &pCSI_Config) != HAL_OK) {
        return -1;
    }

    /* Configure per-VC filtering for ALL virtual channels.
     *
     * For VCs that have at least one enabled pipe, we register the matching
     * (DataTypeClass, DataTypeFormat) pairs so packets are routed.
     *
     * For VCs that have NO enabled pipe, we MUST still program the filter
     * with DataTypeNB = 0: the HAL then clears VCxCFGR1..4 (all DTxEN bits
     * = 0), which drops all packets for that VC at the CSI filter stage.
     * Leaving the filter at its reset/previous state can let unhandled
     * packets reach the CSI demux, back-pressure the CSI RX FIFO and
     * trigger a PIPE OVR on the first frame (observed on multi-stream
     * sensor configs where only one VC is consumed). */
    for (uint32_t vc = 0; vc < 4; vc++) {
        DCMIPP_CSI_VCFilteringConfTypeDef vc_filter = { 0 };
        uint32_t vc_enum = app_utils_map_vc(vc);

        for (uint32_t i = 0; i < 3; i++) {
            if (!conf->pipe[i].enable) {
                continue;
            }
            if (conf->pipe[i].virtual_channel != vc) {
                continue;
            }

            uint32_t dt_class = ((uint32_t)conf->pipe[i].data_type) & 0x3FU;
            uint32_t dt_format = conf->pipe[i].data_type_format;

            bool already = false;
            for (uint32_t k = 0; k < vc_filter.DataTypeNB; k++) {
                if (vc_filter.DataTypeClass[k] == dt_class) {
                    already = true;
                    break;
                }
            }
            if (already) {
                continue;
            }
            if (vc_filter.DataTypeNB >= MAX_DATATYPE_NB) {
                return -1;
            }

            vc_filter.DataTypeClass[vc_filter.DataTypeNB] = dt_class;
            vc_filter.DataTypeFormat[vc_filter.DataTypeNB] = dt_format;
            vc_filter.DataTypeNB++;
        }

        /* Always program the filter (DataTypeNB == 0 acts as a drop-all
         * filter for this VC, which is exactly what we want for unused VCs). */
        if (HAL_DCMIPP_CSI_SetVCFilteringConfig(&hdcmipp, vc_enum, &vc_filter) != HAL_OK) {
            return -1;
        }
    }

    for (uint32_t i = 0; i < 3; i++) {
        if (!conf->pipe[i].enable) {
            continue;
        }

        if (conf->pipe[i].disable_share) {
            (void)HAL_DCMIPP_PIPE_CSI_DisableShare(&hdcmipp, conf->pipe[i].pipe);
        }

        pCSI_PipeConfig.DataTypeMode = DCMIPP_DTMODE_DTIDA;
        pCSI_PipeConfig.DataTypeIDA = conf->pipe[i].data_type;
        pCSI_PipeConfig.DataTypeIDB = 0;
        if (HAL_DCMIPP_CSI_PIPE_SetConfig(&hdcmipp, conf->pipe[i].pipe, &pCSI_PipeConfig) != HAL_OK) {
            return -1;
        }

        pPipeConfig.FrameRate = conf->pipe[i].frame_sampling_rate;
        /* Per-pipe source size (one per VC/stream). Fall back to the top-level
         * conf->frame_width/height for single-stream callers that don't set
         * the input_* fields. */
        uint32_t src_width = (conf->pipe[i].input_width != 0U) ? conf->pipe[i].input_width : conf->frame_width;
        uint32_t src_height = (conf->pipe[i].input_height != 0U) ? conf->pipe[i].input_height : conf->frame_height;
        uint32_t out_width = (conf->pipe[i].output_width != 0U) ? conf->pipe[i].output_width : src_width;
        uint32_t out_height = (conf->pipe[i].output_height != 0U) ? conf->pipe[i].output_height : src_height;
        if ((out_width == 0U) || (out_height == 0U) || (out_width > src_width) || (out_height > src_height)) {
            return -1;
        }

        uint32_t bytes_per_pixel = app_utils_bytes_per_pixel_from_packer(conf->pipe[i].pixel_packer_format);
        uint32_t min_stride = app_utils_align16(out_width * bytes_per_pixel);
        uint32_t pitch = (conf->pipe[i].line_stride != 0U) ? conf->pipe[i].line_stride : min_stride;
        if (pitch < min_stride) {
            pitch = min_stride;
        }

        pPipeConfig.PixelPipePitch = pitch;
        pPipeConfig.PixelPackerFormat = conf->pipe[i].pixel_packer_format;
        if (HAL_DCMIPP_PIPE_SetConfig(&hdcmipp, conf->pipe[i].pipe, &pPipeConfig) != HAL_OK) {
            return -1;
        }

        /* If output size is smaller than the source frame, configure downsize (pipe1/2) or crop (pipe0). */
        if ((out_width != src_width) || (out_height != src_height)) {
            if ((conf->pipe[i].pipe == DCMIPP_PIPE1) || (conf->pipe[i].pipe == DCMIPP_PIPE2)) {
                /* Downsize ratio is a fixed-point (13 fractional bits): 8192 = 1x, 16384 = 2x, ... */
                uint32_t hratio =
                    (uint32_t)((8192ULL * (uint64_t)src_width + (uint64_t)out_width / 2ULL) / (uint64_t)out_width);
                uint32_t vratio =
                    (uint32_t)((8192ULL * (uint64_t)src_height + (uint64_t)out_height / 2ULL) / (uint64_t)out_height);

                /* Division factor: 1023 = 1x, 128 ~= 8x */
                uint32_t hdiv =
                    (uint32_t)((1023ULL * (uint64_t)out_width + (uint64_t)src_width / 2ULL) / (uint64_t)src_width);
                uint32_t vdiv =
                    (uint32_t)((1023ULL * (uint64_t)out_height + (uint64_t)src_height / 2ULL) / (uint64_t)src_height);

                if ((hratio < 8192U) || (vratio < 8192U) || (hratio > 65535U) || (vratio > 65535U)) {
                    return INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER;
                }
                if ((hdiv < 0x80U) || (vdiv < 0x80U) || (hdiv > 0x3FFU) || (vdiv > 0x3FFU)) {
                    return INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER;
                }

                DCMIPP_DownsizeTypeDef downsize = {
                    .VSize = (out_height - 1U),
                    .HSize = (out_width - 1U),
                    .VRatio = vratio,
                    .HRatio = hratio,
                    .VDivFactor = vdiv,
                    .HDivFactor = hdiv,
                };

                if (HAL_DCMIPP_PIPE_SetDownsizeConfig(&hdcmipp, conf->pipe[i].pipe, &downsize) != HAL_OK) {
                    return INTERFACE_PLATFORM_ERROR;
                }
                if (HAL_DCMIPP_PIPE_EnableDownsize(&hdcmipp, conf->pipe[i].pipe) != HAL_OK) {
                    return INTERFACE_PLATFORM_ERROR;
                }
            } else if (conf->pipe[i].pipe == DCMIPP_PIPE0) {
                /* PIPE0 does not support Downsize: use centered crop as a fallback. */
                DCMIPP_CropConfTypeDef crop = {
                    .VStart = (src_height - out_height) / 2U,
                    .HStart = (src_width - out_width) / 2U,
                    .VSize = out_height,
                    .HSize = out_width,
                    .PipeArea = DCMIPP_POSITIVE_AREA,
                };
                if (HAL_DCMIPP_PIPE_SetCropConfig(&hdcmipp, conf->pipe[i].pipe, &crop) != HAL_OK) {
                    return INTERFACE_PLATFORM_ERROR;
                }
                if (HAL_DCMIPP_PIPE_EnableCrop(&hdcmipp, conf->pipe[i].pipe) != HAL_OK) {
                    return INTERFACE_PLATFORM_ERROR;
                }
            }
        } else {
            if ((conf->pipe[i].pipe == DCMIPP_PIPE1) || (conf->pipe[i].pipe == DCMIPP_PIPE2)) {
                (void)HAL_DCMIPP_PIPE_DisableDownsize(&hdcmipp, conf->pipe[i].pipe);
            } else if (conf->pipe[i].pipe == DCMIPP_PIPE0) {
                (void)HAL_DCMIPP_PIPE_DisableCrop(&hdcmipp, conf->pipe[i].pipe);
            }
        }

        if (conf->pipe[i].enable_demosaic) {
            DCMIPP_RawBayer2RGBConfTypeDef rawBayerCfg;
            HAL_DCMIPP_PIPE_GetISPRawBayer2RGBConfig(&hdcmipp, conf->pipe[i].pipe, &rawBayerCfg);
            rawBayerCfg.RawBayerType = conf->pipe[i].rawbayer_type;
            rawBayerCfg.VLineStrength = DCMIPP_RAWBAYER_ALGO_STRENGTH_8;
            rawBayerCfg.HLineStrength = DCMIPP_RAWBAYER_ALGO_STRENGTH_8;
            rawBayerCfg.EdgeStrength = DCMIPP_RAWBAYER_ALGO_STRENGTH_16;
            rawBayerCfg.PeakStrength = DCMIPP_RAWBAYER_ALGO_STRENGTH_4;
            if (HAL_DCMIPP_PIPE_SetISPRawBayer2RGBConfig(&hdcmipp, conf->pipe[i].pipe, &rawBayerCfg) != HAL_OK) {
                return INTERFACE_PLATFORM_ERROR;
            }
            if (HAL_DCMIPP_PIPE_EnableISPRawBayer2RGB(&hdcmipp, conf->pipe[i].pipe) != HAL_OK) {
                return INTERFACE_PLATFORM_ERROR;
            }
        }
    }

    dcmipp_security();

    for (uint32_t i = 0; i < 3; i++) {
        if (!conf->pipe[i].enable) {
            continue;
        }
        uint32_t vc_enum = app_utils_map_vc(conf->pipe[i].virtual_channel);
        if (HAL_DCMIPP_CSI_PIPE_Start(&hdcmipp, conf->pipe[i].pipe, vc_enum,
                                      (uint32_t)conf->pipe[i].frame_buffer_address, DCMIPP_MODE_CONTINUOUS) != HAL_OK) {
            return INTERFACE_PLATFORM_ERROR;
        }
    }

    return INTERFACE_PLATFORM_OK;
}

int app_utils_img_sensor_extract_screen_conf(img_sensor_ctx_t *ctx, uint32_t *framebuffer_address,
                                             app_utils_screen_conf_t *out_conf) {

    if (!ctx || !out_conf) {
        return -1;
    }

    ll_img_sensor_stream_id_t stream_id;
    img_sensor_error_t error;
    ll_img_sensor_stream_ctrl_t stream_ctrl;
    ll_img_sensor_capabilities_t capabilities;
    bool stream_found = false;

    error = ctx->get_capabilities(ctx, &capabilities);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return -1;
    }

    // Find the first enabled stream
    for (int i = 0; i < capabilities.total_streams; i++) {
        stream_id = capabilities.stream[i];
        if (stream_id.type != LL_IMG_SENSOR_STREAM_TYPE_IMG) {
            continue; // Skip non-image streams
        }
        error = ctx->get_stream_ctrl(ctx, stream_id, &stream_ctrl);
        if (error != IMG_SENSOR_ERROR_NONE) {
            return -1;
        }
        if (stream_ctrl.enable) {
            stream_found = true;
            break;
        }
    }
    if (!stream_found) {
        return -1; // No enabled image stream found
    }

    return app_utils_img_sensor_extract_screen_conf_advance(ctx, stream_id, framebuffer_address, out_conf);
}

int app_utils_img_sensor_extract_screen_conf_advance(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                                     uint32_t *framebuffer_address, app_utils_screen_conf_t *out_conf);

/* Fill ONE LTDC layer entry from a sensor stream.
 * Returns the layer's width/height through out_width/out_height so the caller
 * can stitch several layers (side-by-side display). */
static int app_utils_fill_screen_layer_from_stream(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                                   uint32_t *framebuffer_address, uint32_t x_offset, uint32_t y_offset,
                                                   app_utils_screen_layer_conf_t *out_layer, uint32_t *out_width,
                                                   uint32_t *out_height) {
    if (!ctx || !out_layer || !framebuffer_address || !out_width || !out_height) {
        return -1;
    }

    img_sensor_error_t img_error;
    ll_img_sensor_selection_t selection;

    img_error = ctx->get_selection(ctx, stream_id, &selection);
    if (img_error != IMG_SENSOR_ERROR_NONE) {
        return -1;
    }

    uint32_t native_width = selection.x_end - selection.x_start + 1U;
    uint32_t native_height = selection.y_end - selection.y_start + 1U;
    uint32_t binning_coeff = BINNING_TO_COEFF(selection.binning);
    uint32_t subsampling_coeff = SUBSAMPLING_TO_COEFF(selection.subsampling);
    if (binning_coeff == 0U) {
        binning_coeff = 1U;
    }
    if (subsampling_coeff == 0U) {
        subsampling_coeff = 1U;
    }

    img_sensor_pixel_pattern_t pixel_pattern;
    img_error = ctx->get_pixel_pattern(ctx, stream_id, &pixel_pattern);
    if (img_error != IMG_SENSOR_ERROR_NONE) {
        return -1;
    }

    uint32_t width = (native_width / binning_coeff) / subsampling_coeff;
    uint32_t height = (native_height / binning_coeff) / subsampling_coeff;

    uint32_t pixel_format;
    switch (pixel_pattern) {
    case IMG_SENSOR_PIXEL_PATTERN_RGGB:
    case IMG_SENSOR_PIXEL_PATTERN_GRBG:
    case IMG_SENSOR_PIXEL_PATTERN_GBRG:
    case IMG_SENSOR_PIXEL_PATTERN_BGGR:
        pixel_format = LTDC_PIXEL_FORMAT_RGB888;
        break;
    case IMG_SENSOR_PIXEL_PATTERN_MONO:
    case IMG_SENSOR_PIXEL_PATTERN_IR:
        pixel_format = LTDC_PIXEL_FORMAT_L8;
        break;
    default:
        return INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER;
    }

    out_layer->enable = true;
    out_layer->x_offset = x_offset;
    out_layer->y_offset = y_offset;
    out_layer->width = width;
    out_layer->height = height;
    out_layer->pixel_format = pixel_format;
    out_layer->framebuffer_address = framebuffer_address;

    *out_width = width;
    *out_height = height;
    return 0;
}

int app_utils_img_sensor_extract_screen_conf_advance(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                                     uint32_t *framebuffer_address, app_utils_screen_conf_t *out_conf) {
    if (!ctx || !out_conf || !framebuffer_address) {
        return -1;
    }

    memset(out_conf, 0, sizeof(*out_conf));

    uint32_t w, h;
    int ret = app_utils_fill_screen_layer_from_stream(ctx, stream_id, framebuffer_address, 0U, 0U, &out_conf->layer[0],
                                                      &w, &h);
    if (ret != 0) {
        handle_error();
        return ret;
    }

    out_conf->width = w;
    out_conf->height = h;
    out_conf->layer[1].enable = false;

    return INTERFACE_PLATFORM_OK;
}

/* Two sensor streams displayed side-by-side: left on layer[0], right on layer[1].
 * Total screen width = wLeft + wRight, height = max(hLeft, hRight). */
int app_utils_img_sensor_extract_screen_conf_dual(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t left_stream_id,
                                                  uint32_t *left_framebuffer_address,
                                                  ll_img_sensor_stream_id_t right_stream_id,
                                                  uint32_t *right_framebuffer_address,
                                                  app_utils_screen_conf_t *out_conf) {
    if (!ctx || !out_conf || !left_framebuffer_address || !right_framebuffer_address) {
        return -1;
    }

    memset(out_conf, 0, sizeof(*out_conf));

    uint32_t w_left = 0, h_left = 0;
    int ret = app_utils_fill_screen_layer_from_stream(ctx, left_stream_id, left_framebuffer_address, 0U, 0U,
                                                      &out_conf->layer[0], &w_left, &h_left);
    if (ret != 0) {
        return ret;
    }

    uint32_t w_right = 0, h_right = 0;
    ret = app_utils_fill_screen_layer_from_stream(ctx, right_stream_id, right_framebuffer_address, w_left, 0U,
                                                  &out_conf->layer[1], &w_right, &h_right);
    if (ret != 0) {
        return ret;
    }

    out_conf->width = w_left + w_right;
    out_conf->height = (h_left > h_right) ? h_left : h_right;

    return INTERFACE_PLATFORM_OK;
}

int app_utils_screen_apply_conf(const app_utils_screen_conf_t *conf) {
    if (!conf) {
        return -1;
    }
    LTDC_LayerCfgTypeDef pLayerCfg = { 0 };

    uint32_t lcd_hsync = 8;
    uint32_t lcd_hbp = 16;
    uint32_t lcd_hfp = 16;
    uint32_t lcd_vsync = 2;
    uint32_t lcd_vbp = 8;
    uint32_t lcd_vfp = 8;
    uint32_t lcd_active_w = conf->width;
    uint32_t lcd_active_h = conf->height;

    /* Make sure HAL_LTDC_Init() actually reconfigures the peripheral. If the
     * handle is already in HAL_LTDC_STATE_READY (e.g. screen_apply_conf was
     * called once before), HAL_LTDC_Init() returns immediately without
     * re-programming registers, and stale layer cfg from the previous call
     * keeps driving the panel. DeInit forces a full re-init. */
    hltdc.Instance = LTDC;
    (void)HAL_LTDC_DeInit(&hltdc);

    hltdc.Instance = LTDC;
    hltdc.Init.HSPolarity = LTDC_HSPOLARITY_AL;
    hltdc.Init.VSPolarity = LTDC_VSPOLARITY_AL;
    hltdc.Init.DEPolarity = LTDC_DEPOLARITY_AL;
    hltdc.Init.PCPolarity = LTDC_PCPOLARITY_IPC;
    hltdc.Init.HorizontalSync = lcd_hsync - 1;
    hltdc.Init.VerticalSync = lcd_vsync - 1;
    hltdc.Init.AccumulatedHBP = lcd_hsync + lcd_hbp - 1;
    hltdc.Init.AccumulatedVBP = lcd_vsync + lcd_vbp - 1;
    hltdc.Init.AccumulatedActiveW = lcd_hsync + lcd_hbp + lcd_active_w - 1;
    hltdc.Init.AccumulatedActiveH = lcd_vsync + lcd_vbp + lcd_active_h - 1;
    hltdc.Init.TotalWidth = lcd_hsync + lcd_hbp + lcd_active_w + lcd_hfp - 1;
    hltdc.Init.TotalHeigh = lcd_vsync + lcd_vbp + lcd_active_h + lcd_vfp - 1;
    hltdc.Init.Backcolor.Blue = 0;
    hltdc.Init.Backcolor.Green = 0x0;
    hltdc.Init.Backcolor.Red = 0;
    if (HAL_LTDC_Init(&hltdc) != HAL_OK) {
        Error_Handler();
    }
    for (uint32_t i = 0; i < 2; i++) {
        if (conf->layer[i].enable) {
            /* Configure the Layer */
            pLayerCfg.WindowX0 = conf->layer[i].x_offset;
            pLayerCfg.WindowX1 = conf->layer[i].x_offset + conf->layer[i].width;
            pLayerCfg.WindowY0 = conf->layer[i].y_offset;
            pLayerCfg.WindowY1 = conf->layer[i].y_offset + conf->layer[i].height;
            pLayerCfg.PixelFormat = conf->layer[i].pixel_format;

            pLayerCfg.Alpha = 255;
            pLayerCfg.Alpha0 = 0;
            pLayerCfg.BlendingFactor1 = LTDC_BLENDING_FACTOR1_PAxCA;
            pLayerCfg.BlendingFactor2 = LTDC_BLENDING_FACTOR2_PAxCA;
            pLayerCfg.FBStartAdress = (uint32_t)conf->layer[i].framebuffer_address;
            pLayerCfg.ImageWidth = conf->layer[i].width;
            pLayerCfg.ImageHeight = conf->layer[i].height;
            pLayerCfg.Backcolor.Blue = 0;
            pLayerCfg.Backcolor.Green = 0;
            pLayerCfg.Backcolor.Red = 0;
            if (HAL_LTDC_ConfigLayer(&hltdc, &pLayerCfg, (uint32_t)i) != HAL_OK) {
                Error_Handler();
            }
        }
    }
    screen_security();
    screen_start();

    return 0;
}

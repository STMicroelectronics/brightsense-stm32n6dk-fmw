/**
 ******************************************************************************
 * @file    app_isp_utils_is_ll.c
 * @author  IMD Software Team
 * @brief   ISP helpers of the streaming applications (low-level image sensor
 *          API).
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
#include "img_sensor_type.h"
#include "isp_api.h"
#include "ll_img_sensor.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>

// Convert a gain ratio (linear, e.g. 2.0 = 2x) to milli-decibels (mdB).
// Formula: mdB = 20000 * log10(ratio)
static uint32_t gain_ratio_to_mdb(float ratio) {
    if (ratio <= 1.0f) {
        return 0;
    }
    return (uint32_t)(20000.0f * log10f(ratio));
}

// Convert milli-decibels (mdB) to a gain ratio (linear).
// Formula: ratio = 10^(mdB / 20000)
static float gain_mdb_to_ratio(int32_t mdb) {
    if (mdb <= 0) {
        return 1.0f;
    }
    return powf(10.0f, (float)mdb / 20000.0f);
}

extern ISP_HandleTypeDef hIsp;

// Convert an img_sensor pixel pattern into the matching ISP demosaicing/bayer type.
ISP_StatusTypeDef app_utils_isp_pixel_pattern_to_bayer(img_sensor_pixel_pattern_t pixel_pattern,
                                                       ISP_DemosTypeTypeDef *bayer_pattern) {
    if (!bayer_pattern) {
        return ISP_ERR_EINVAL;
    }
    switch (pixel_pattern) {
    case IMG_SENSOR_PIXEL_PATTERN_RGGB:
        *bayer_pattern = ISP_DEMOS_TYPE_RGGB;
        break;
    case IMG_SENSOR_PIXEL_PATTERN_GRBG:
        *bayer_pattern = ISP_DEMOS_TYPE_GRBG;
        break;
    case IMG_SENSOR_PIXEL_PATTERN_GBRG:
        *bayer_pattern = ISP_DEMOS_TYPE_GBRG;
        break;
    case IMG_SENSOR_PIXEL_PATTERN_BGGR:
        *bayer_pattern = ISP_DEMOS_TYPE_BGGR;
        break;
    case IMG_SENSOR_PIXEL_PATTERN_MONO:
        *bayer_pattern = ISP_DEMOS_TYPE_MONO;
        break;
    default:
        return ISP_ERR_EINVAL; // Unsupported pixel pattern
    }
    return ISP_OK;
}

// callback for DCMIPP VSYNC event, this will be called in interrupt context, so it should be as fast as possible and
// not do any heavy processing
void isp_process_vsync(uint32_t Pipe) {
    if (Pipe == DCMIPP_PIPE1) {
        /* Call the IPS statistics handler */
        ISP_IncMainFrameId(&hIsp);
        ISP_GatherStatistics(&hIsp);
        ISP_OutputMeta(&hIsp);
    }
}

void isp_process_frame(uint32_t Pipe) {
    switch (Pipe) {
    case DCMIPP_PIPE0:
        ISP_IncDumpFrameId(&hIsp);
        break;
    case DCMIPP_PIPE2:
        ISP_IncAncillaryFrameId(&hIsp);
        break;
    }
}

// binding to control sensor
ISP_StatusTypeDef GetSensorInfo(uint32_t Instance, ISP_SensorInfoTypeDef *Info) {
    app_utils_isp_img_sensor_handle_t *handle = (app_utils_isp_img_sensor_handle_t *)Instance;
    img_sensor_ctx_t *ctx = handle->ctx;
    ll_img_sensor_stream_id_t stream_id = handle->stream_id;
    img_sensor_error_t error;
    ll_img_sensor_stream_capabilities_t stream_capabilities;
    float gain_ratio_min, gain_ratio_max;
    uint32_t exp_us_min, exp_us_max;
    bool rounded;
    img_sensor_pixel_pattern_t pixel_pattern;
    img_sensor_pixel_depth_t pixel_depth;
    ll_img_sensor_selection_t selection;
    uint32_t raw_width, raw_height;
    uint32_t binning_coeff, subsampling_coeff;

    if (!ctx || !Info) {
        return ISP_ERR_EINVAL;
    }
    snprintf(Info->name, ISP_SENSOR_INFO_MAX_LENGTH, "Generic Image Sensor");
    error = ctx->get_stream_capabilities(ctx, stream_id, &stream_capabilities);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    // Convert capabilities to sensor info (including gain ratios to milli-decibels)
    error = ctx->conv.analog_gain_from_reg(ctx, stream_capabilities.gain_analog.min, &gain_ratio_min);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    error = ctx->conv.analog_gain_from_reg(ctx, stream_capabilities.gain_analog.max, &gain_ratio_max);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    Info->gain_min = gain_ratio_to_mdb(gain_ratio_min);
    // gain_ratio_to_mdb truncates; round up so the ISP minimum stays above the driver minimum
    if (gain_mdb_to_ratio(Info->gain_min) < gain_ratio_min) {
        Info->gain_min++;
    }
    Info->gain_max = gain_ratio_to_mdb(gain_ratio_max);
    Info->again_max = Info->gain_max;

    // Convert exposure: lines -> us for the ISP
    error = ctx->conv.lines_to_us(ctx, stream_id, stream_capabilities.exposure_time.min, &exp_us_min, &rounded);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    // lines_to_us truncates; adding 1 us ensures the ISP minimum exposure is above the driver minimum
    if (rounded) {
        exp_us_min++;
    }
    error = ctx->conv.lines_to_us(ctx, stream_id, stream_capabilities.exposure_time.max, &exp_us_max, &rounded);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    Info->exposure_min = exp_us_min;
    Info->exposure_max = exp_us_max;

    error = ctx->get_pixel_pattern(ctx, stream_id, &pixel_pattern);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    ISP_DemosTypeTypeDef bayer_pattern;
    if (app_utils_isp_pixel_pattern_to_bayer(pixel_pattern, &bayer_pattern) != ISP_OK) {
        return ISP_ERR_EINVAL;
    }
    Info->bayer_pattern = (uint8_t)bayer_pattern;
    error = ctx->get_pixel_depth(ctx, stream_id, &pixel_depth);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    Info->color_depth = PIXEL_DEPTH_TO_BPP(pixel_depth);
    error = ctx->get_selection(ctx, stream_id, &selection);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    // Compute output size from selection (coordinates are inclusive: x_end is the last pixel)
    raw_width = selection.x_end - selection.x_start + 1U;
    raw_height = selection.y_end - selection.y_start + 1U;

    // Apply binning/subsampling
    binning_coeff = BINNING_TO_COEFF(selection.binning);
    subsampling_coeff = SUBSAMPLING_TO_COEFF(selection.subsampling);

    Info->width = raw_width / (binning_coeff * subsampling_coeff);
    Info->height = raw_height / (binning_coeff * subsampling_coeff);
    return ISP_OK;
}

ISP_StatusTypeDef SetSensorGain(uint32_t Instance, int32_t Gain) {
    app_utils_isp_img_sensor_handle_t *handle = (app_utils_isp_img_sensor_handle_t *)Instance;
    img_sensor_ctx_t *ctx = handle->ctx;
    ll_img_sensor_stream_id_t stream_id = handle->stream_id;
    img_sensor_error_t error;
    ll_img_sensor_stream_capabilities_t stream_capabilities;
    ll_img_sensor_expo_gain_t exposure_gain;
    float again_ratio;
    uint32_t again_reg;
    bool rounded;

    if (!ctx) {
        return ISP_ERR_EINVAL;
    }

    error = ctx->get_stream_capabilities(ctx, stream_id, &stream_capabilities);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }

    error = ctx->get_exposure(ctx, stream_id, &exposure_gain);

    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    // Convert incoming gain from mdB -> ratio -> register
    again_ratio = gain_mdb_to_ratio(Gain);
    error = ctx->conv.analog_gain_to_reg(ctx, again_ratio, &again_reg, &rounded);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    /* Force digital gain to a neutral 1.0x (no extra amplification): the ISP
     * only drives the analog gain. */
    uint32_t dgain_reg;
    bool dgain_rounded;
    error = ctx->conv.digital_gain_to_reg(ctx, 1.0f, &dgain_reg, &dgain_rounded);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    exposure_gain.mode = IMG_SENSOR_EXPOSURE_MODE_MANUAL;
    exposure_gain.config.manual.gain_analog = again_reg;
    exposure_gain.config.manual.gain_digital = dgain_reg;
    error = ctx->set_exposure(ctx, stream_id, exposure_gain);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    return ISP_OK;
}

ISP_StatusTypeDef GetSensorGain(uint32_t Instance, int32_t *Gain) {
    app_utils_isp_img_sensor_handle_t *handle = (app_utils_isp_img_sensor_handle_t *)Instance;
    img_sensor_ctx_t *ctx = handle->ctx;
    ll_img_sensor_stream_id_t stream_id = handle->stream_id;
    img_sensor_error_t error;
    ll_img_sensor_expo_gain_t exposure_gain;
    float gain_ratio;

    if (!ctx || !Gain) {
        return ISP_ERR_EINVAL;
    }
    error = ctx->get_exposure(ctx, stream_id, &exposure_gain);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    // Convert register gain -> ratio -> mdB for the ISP
    error = ctx->conv.analog_gain_from_reg(ctx, exposure_gain.config.manual.gain_analog, &gain_ratio);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    *Gain = (int32_t)gain_ratio_to_mdb(gain_ratio);
    return ISP_OK;
}

ISP_StatusTypeDef SetSensorExposure(uint32_t Instance, int32_t Exposure) {
    app_utils_isp_img_sensor_handle_t *handle = (app_utils_isp_img_sensor_handle_t *)Instance;
    img_sensor_ctx_t *ctx = handle->ctx;
    ll_img_sensor_stream_id_t stream_id = handle->stream_id;
    img_sensor_error_t error;
    ll_img_sensor_expo_gain_t exposure_gain;
    uint32_t lines;
    bool rounded;

    if (!ctx) {
        return ISP_ERR_EINVAL;
    }

    error = ctx->get_exposure(ctx, stream_id, &exposure_gain);

    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    // Convert incoming exposure from us -> lines
    error = ctx->conv.us_to_lines(ctx, stream_id, (uint32_t)Exposure, &lines, &rounded);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    exposure_gain.mode = IMG_SENSOR_EXPOSURE_MODE_MANUAL;
    exposure_gain.config.manual.exposure_time = lines;
    error = ctx->set_exposure(ctx, stream_id, exposure_gain);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    return ISP_OK;
}
ISP_StatusTypeDef GetSensorExposure(uint32_t Instance, int32_t *Exposure) {
    app_utils_isp_img_sensor_handle_t *handle = (app_utils_isp_img_sensor_handle_t *)Instance;
    img_sensor_ctx_t *ctx = handle->ctx;
    ll_img_sensor_stream_id_t stream_id = handle->stream_id;
    img_sensor_error_t error;
    ll_img_sensor_expo_gain_t exposure_gain;
    uint32_t exp_us;
    bool rounded;

    if (!ctx || !Exposure) {
        return ISP_ERR_EINVAL;
    }

    error = ctx->get_exposure(ctx, stream_id, &exposure_gain);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    // Convert exposure lines → us for the ISP
    error = ctx->conv.lines_to_us(ctx, stream_id, exposure_gain.config.manual.exposure_time, &exp_us, &rounded);
    if (error != IMG_SENSOR_ERROR_NONE) {
        return ISP_ERR_EINVAL;
    }
    *Exposure = (int32_t)exp_us;
    return ISP_OK;
}

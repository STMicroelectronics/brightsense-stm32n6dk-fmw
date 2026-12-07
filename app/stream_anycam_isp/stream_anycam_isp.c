/**
 ******************************************************************************
 * @file    stream_anycam_isp.c
 * @author  IMD Software Team
 * @brief   Auto-detecting camera streaming application with ISP processing.
 *
 *          Same auto-detect flow as stream_anycam: each supported sensor driver
 *          is tried in turn and the first one that answers on the bus is used.
 *
 *          The ISP IQ tuning matching the detected sensor is then applied
 *          (based on the combo sensor family/optical_variant).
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
#include "img_sensor.h"
#include "img_sensor_type.h"
#include "interface_device_is.h"
#include "interface_platform.h"
#include "isp_api.h"
#include "isp_params.h"
#include "main.h"
#include "vd1943.h"
#include "vd55g1.h"
#include "vd56g3.h"

/* Stream at the screen resolution */
#define FRAME_WIDTH       800
#define FRAME_HEIGHT      480
#define FRAME_BUFFER_SIZE (FRAME_WIDTH * FRAME_HEIGHT * 3)

extern I2C_HandleTypeDef hi2c1;
extern DCMIPP_HandleTypeDef hdcmipp;
ISP_HandleTypeDef hIsp;

__attribute__((aligned(32))) __attribute__((section(".psram_section"))) volatile uint8_t buff_csi[FRAME_BUFFER_SIZE];

/* Low-level driver contexts (single instance each). */
static ll_img_sensor_vd56g3_ctx_t vd56g3_ll_ctx;
static ll_img_sensor_vd1943_ctx_t vd1943_ll_ctx;
static ll_img_sensor_vd55g1_ctx_t vd55g1_ll_ctx;

/* Product family, known from the sensor that answered on the bus. */
typedef enum {
    SENSOR_FAMILY_VD56G3,
    SENSOR_FAMILY_VD1943,
    SENSOR_FAMILY_VD55G1,
} sensor_family_t;

/* Instantiate + init the VD56G3. Returns IMG_SENSOR_ERROR_NONE if sensor answers. */
static img_sensor_error_t detect_vd56g3(img_sensor_ctx_t *sensor, ll_img_sensor_vd56g3_ctx_t *ll_ctx,
                                       const img_sensor_io_t *io_ctrl) {
    img_sensor_hw_config_t hw_config = {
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
            .bitrate = 1608000000,
        },
    };

    vd56g3_new(sensor, ll_ctx);
    return img_sensor_init(sensor, &hw_config, io_ctrl);
}


/* Instantiate + init the VD1943. Returns IMG_SENSOR_ERROR_NONE if sensor answers. */
static img_sensor_error_t detect_vd1943(img_sensor_ctx_t *sensor, ll_img_sensor_vd1943_ctx_t *ll_ctx,
                                       const img_sensor_io_t *io_ctrl) {
    img_sensor_hw_config_t hw_config = {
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
            .bitrate = 2000000000,
        },
    };

    vd1943_new(sensor, ll_ctx);
    return img_sensor_init(sensor, &hw_config, io_ctrl);
}

/* Instantiate + init the VD55G1 family. Returns IMG_SENSOR_ERROR_NONE if sensor answers. */
static img_sensor_error_t detect_vd55g1(img_sensor_ctx_t *sensor, ll_img_sensor_vd55g1_ctx_t *ll_ctx,
                                       const img_sensor_io_t *io_ctrl) {
    img_sensor_hw_config_t hw_config = {
        .comm.i2c.address = 0x20,
        .comm.i2c.address_size = 2,
        .comm.bus = BUS_TYPE_I2C,
        .comm.bus_handler = &hi2c1,
        .ext_clock = 12000000U,
        .mipi = {
            /* The VD55G1 only supports a single MIPI CSI-2 data lane. */
            .lane_count = 1,
            .clock_lane = { .phys_id = 0, .swap_polarity = true },
            .data_lanes = {
                { .phys_id = 1, .swap_polarity = true },
            },
            .bitrate = 1200000000,
        },
    };

    vd55g1_new(sensor, ll_ctx);
    return img_sensor_init(sensor, &hw_config, io_ctrl);
}

/* Detect the connected sensor; output its family. */
static img_sensor_error_t auto_detect(img_sensor_ctx_t *sensor, const img_sensor_io_t *io_ctrl,
                                      sensor_family_t *family) {
    img_sensor_error_t ret;

    ret = detect_vd56g3(sensor, &vd56g3_ll_ctx, io_ctrl);
    if (ret == IMG_SENSOR_ERROR_NONE) {
        *family = SENSOR_FAMILY_VD56G3;
        return ret;
    }

    ret = detect_vd1943(sensor, &vd1943_ll_ctx, io_ctrl);
    if (ret == IMG_SENSOR_ERROR_NONE) {
        *family = SENSOR_FAMILY_VD1943;
        return ret;
    }

    ret = detect_vd55g1(sensor, &vd55g1_ll_ctx, io_ctrl);
    if (ret == IMG_SENSOR_ERROR_NONE) {
        *family = SENSOR_FAMILY_VD55G1;
        return ret;
    }

    return IMG_SENSOR_ERROR_NOT_FOUND;
}

int app() {
    img_sensor_ctx_t sensor;
    img_sensor_io_t io_ctrl;
    sensor_family_t family;
    img_sensor_pixel_pattern_t pixel_pattern;
    img_sensor_capabilities_t sensor_capabilities;
    ll_img_sensor_stream_id_t stream_img;
    app_utils_dcmipp_conf_t dcmipp_conf;
    app_utils_screen_conf_t screen_conf;
    uint32_t scale = 1;
    ISP_IQParamTypeDef isp_iq_params;
    ISP_AppliHelpersTypeDef isp_appli_helpers;
    app_utils_isp_img_sensor_handle_t sensor_handle;
    img_sensor_error_t error;
    ISP_StatusTypeDef isp_error;
    interface_platform_error_t platform_error;
    int ret;

    if (start_enable_ext_mem() != INTERFACE_PLATFORM_OK) {
        handle_error();
    }

    /* IO functions provided by the platform. */
    io_ctrl = (img_sensor_io_t){
        .control_pin = interface_device_control_pin,
        .read = interface_device_read,
        .write = interface_device_write,
        .delay = interface_device_delay,
    };

    /* Detect the connected sensor and remember its family. */
    error = auto_detect(&sensor, &io_ctrl, &family);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error(); // No camera detected
    }

    stream_img = (ll_img_sensor_stream_id_t){ .id = 0, .type = LL_IMG_SENSOR_STREAM_TYPE_IMG };

    /* Read the pixel pattern to know the mono / colour variant. */
    error = img_sensor_get_pixel_pattern(&sensor, &pixel_pattern);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    /* Apply the ISP IQ tuning for the detected sensor (mono vs colour variant). */
    if (family == SENSOR_FAMILY_VD56G3) {
        isp_iq_params = (pixel_pattern == IMG_SENSOR_PIXEL_PATTERN_MONO)
                            ? *isp_params_vd56g3
                            : *isp_params_vd66gy;
    } else if (family == SENSOR_FAMILY_VD1943) {
        isp_iq_params = (pixel_pattern == IMG_SENSOR_PIXEL_PATTERN_MONO)
                            ? *isp_params_vd5943
                            : *isp_params_vd1943;
    } else if (family == SENSOR_FAMILY_VD55G1) {
        /* VD55G1 family: ISP tuning is only available for the Bayer (vd65g4)
         * variant. The mono variants (vd55g1 / vd55g4) have no ISP tuning and
         * should be used through the non-ISP streaming apps. */
        if (pixel_pattern == IMG_SENSOR_PIXEL_PATTERN_MONO) {
            handle_error();
        }
        isp_iq_params = *isp_params_vd65g4;
    } else {
        handle_error(); // Unknown sensor family
    }

    /* Identify largest sensor resolution (N x the screen size) */
    error = img_sensor_get_capabilities(&sensor, &sensor_capabilities);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }
    while ((scale + 1) * FRAME_WIDTH <= sensor_capabilities.frame_width.max &&
           (scale + 1) * FRAME_HEIGHT <= sensor_capabilities.frame_height.max) {
        scale++;
    }
    error = img_sensor_set_frame_size(&sensor, scale * FRAME_WIDTH, scale * FRAME_HEIGHT);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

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
    sensor_handle = (app_utils_isp_img_sensor_handle_t){ .ctx = &sensor, .stream_id = stream_img };

    /* Configure ISP demosaicing from the sensor pixel pattern. */
    isp_error = app_utils_isp_pixel_pattern_to_bayer(pixel_pattern, &isp_iq_params.demosaicing.type);
    if (isp_error != ISP_OK) {
        handle_error();
    }

    /* Statistics gathered on the full displayed frame. */
    isp_iq_params.statAreaStatic = (ISP_StatAreaTypeDef){
        .X0 = 0,
        .Y0 = 0,
        .XSize = FRAME_WIDTH,
        .YSize = FRAME_HEIGHT,
    };

    /* Configure DCMIPP from the sensor settings (force downscale). */
    ret = app_utils_img_sensor_extract_dcmipp_conf(&sensor, (uint32_t *)buff_csi, &dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }
    dcmipp_conf.pipe[0].output_width = FRAME_WIDTH;
    dcmipp_conf.pipe[0].output_height = FRAME_HEIGHT;
    dcmipp_conf.pipe[0].line_stride = 0;
    ret = app_utils_apply_dcmipp_conf(&dcmipp_conf);
    if (ret != 0) {
        handle_error();
    }

    ret = app_utils_img_sensor_extract_screen_conf(&sensor, (uint32_t *)buff_csi, &screen_conf);
    if (ret != 0) {
        handle_error();
    }
    screen_conf.width = FRAME_WIDTH;
    screen_conf.height = FRAME_HEIGHT;
    screen_conf.layer[0].width = FRAME_WIDTH;
    screen_conf.layer[0].height = FRAME_HEIGHT;
    ret = app_utils_screen_apply_conf(&screen_conf);
    if (ret != 0) {
        handle_error();
    }

    /* Initialize ISP, register DCMIPP callbacks then start ISP. */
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

    /* Start streaming. */
    error = img_sensor_start(&sensor);
    if (error != IMG_SENSOR_ERROR_NONE) {
        handle_error();
    }

    while (1) {
        isp_error = ISP_BackgroundProcess(&hIsp);
        if (isp_error != ISP_OK) {
            handle_error();
        }
    }

    return 0;
}

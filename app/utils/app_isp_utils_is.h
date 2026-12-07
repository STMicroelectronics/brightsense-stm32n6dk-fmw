/**
 ******************************************************************************
 * @file    app_isp_utils_is.h
 * @author  IMD Software Team
 * @brief   ISP helpers of the streaming applications.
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

#ifndef APP_ISP_UTILS_IS_H
#define APP_ISP_UTILS_IS_H

#include "img_sensor_type.h"
#include "isp_core.h"
#include "ll_img_sensor.h"
typedef struct {
    img_sensor_ctx_t *ctx;
    ll_img_sensor_stream_id_t stream_id;
} app_utils_isp_img_sensor_handle_t;


//function call on event
void isp_process_vsync(uint32_t Pipe);
void isp_process_frame(uint32_t Pipe);

// Convert an img_sensor pixel pattern into the matching ISP demosaicing/bayer type.
ISP_StatusTypeDef app_utils_isp_pixel_pattern_to_bayer(img_sensor_pixel_pattern_t pixel_pattern,
                                                       ISP_DemosTypeTypeDef *bayer_pattern);

// Sensor control functions to be called by ISP
ISP_StatusTypeDef GetSensorInfo (uint32_t Instance, ISP_SensorInfoTypeDef *Info);
ISP_StatusTypeDef SetSensorGain (uint32_t Instance, int32_t Gain);
ISP_StatusTypeDef GetSensorGain (uint32_t Instance, int32_t *Gain);
ISP_StatusTypeDef SetSensorExposure (uint32_t Instance, int32_t Exposure);
ISP_StatusTypeDef GetSensorExposure (uint32_t Instance, int32_t *Exposure);



#endif // APP_ISP_UTILS_IS_H

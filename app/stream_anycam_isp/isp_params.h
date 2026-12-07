/**
 ******************************************************************************
 * @file    isp_params.h
 * @author  IMD Software Team
 * @brief   Per-sensor ISP IQ tunings for the auto-probing ISP application.
 *
 *          The generated *_isp_param_conf.h headers share the same include
 *          guard and declare a common symbol, so they cannot be included
 *          together. Each tuning is therefore defined in its own translation
 *          unit and exposed here through a pointer.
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

#ifndef STREAM_ANYCAM_ISP_PARAMS_H
#define STREAM_ANYCAM_ISP_PARAMS_H

#include "isp_api.h"

extern const ISP_IQParamTypeDef *const isp_params_vd56g3;
extern const ISP_IQParamTypeDef *const isp_params_vd66gy;
extern const ISP_IQParamTypeDef *const isp_params_vd5943;
extern const ISP_IQParamTypeDef *const isp_params_vd1943;
extern const ISP_IQParamTypeDef *const isp_params_vd65g4;

#endif /* STREAM_ANYCAM_ISP_PARAMS_H */

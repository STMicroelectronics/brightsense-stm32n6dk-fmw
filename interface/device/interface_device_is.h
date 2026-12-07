/**
 ******************************************************************************
 * @file    interface_device_is.h
 * @author  IMD Software Team
 * @brief   Image sensor device interface: I2C access, control pins and delay.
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

#ifndef INTERFACE_DEVICE_IS_H
#define INTERFACE_DEVICE_IS_H

#include "img_sensor_type.h"

img_sensor_error_t interface_device_control_pin(img_sensor_ctx_t *ctx, img_sensor_pin_id_t pin_id, img_sensor_pin_state_t state);
img_sensor_error_t interface_device_read(img_sensor_ctx_t *ctx,  uint16_t addr, uint8_t *value, int data_len);
img_sensor_error_t interface_device_write(img_sensor_ctx_t *ctx, uint16_t addr, uint8_t *data, int data_len);
img_sensor_error_t interface_device_delay(img_sensor_ctx_t *ctx, uint32_t delay_in_ms);



#endif // INTERFACE_DEVICE_IS_H

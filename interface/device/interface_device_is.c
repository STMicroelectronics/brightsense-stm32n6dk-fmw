/**
 ******************************************************************************
 * @file    interface_device_is.c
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

#include "interface_device_is.h"

#include "main.h"
#include <stdint.h>

extern I2C_HandleTypeDef hi2c1;

#define TIMEOUT  1000
#define REG_SIZE 2
#include "ll_img_sensor.h"

img_sensor_error_t interface_device_control_pin(img_sensor_ctx_t *ctx, img_sensor_pin_id_t pin_id,
                                                img_sensor_pin_state_t state) {
    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    switch (pin_id) {
    case IMG_SENSOR_PIN_ID_XSHUT:
        if (state == IMG_SENSOR_PIN_STATE_HIGH) {
            HAL_GPIO_WritePin(NRST_CAM_GPIO_Port, NRST_CAM_Pin, GPIO_PIN_SET);
        } else {
            HAL_GPIO_WritePin(NRST_CAM_GPIO_Port, NRST_CAM_Pin, GPIO_PIN_RESET);
        }
        break;
    default:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // Invalid pin ID
    }
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t interface_device_delay(img_sensor_ctx_t *ctx, uint32_t delay_in_ms) {
    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    HAL_Delay(delay_in_ms);
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t interface_device_read(img_sensor_ctx_t *ctx, uint16_t addr, uint8_t *value, int data_len) {
    img_sensor_error_t error = IMG_SENSOR_ERROR_NONE;
    HAL_StatusTypeDef ret = HAL_OK;
    if (!ctx || !value || data_len <= 0) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    switch (ctx->hw_config.comm.bus) {
    case BUS_TYPE_I2C:
        ret = HAL_I2C_Mem_Read((I2C_HandleTypeDef *)ctx->hw_config.comm.bus_handler, ctx->hw_config.comm.i2c.address,
                               addr, ctx->hw_config.comm.i2c.address_size, value, (uint16_t)data_len, TIMEOUT);
        if (ret != HAL_OK) {
            error = IMG_SENSOR_ERROR_COMMUNICATION;
        }
        break;
    case BUS_TYPE_I3C:
    case BUS_TYPE_SPI:
        error = IMG_SENSOR_ERROR_NOT_IMPLEMENTED; // I3C and SPI read not implemented
        break;
    default:
        error = IMG_SENSOR_ERROR_UNKNOWN; // Invalid bus type
        break;
    }

    return error;
}
img_sensor_error_t interface_device_write(img_sensor_ctx_t *ctx, uint16_t addr, uint8_t *data, int data_len) {
    img_sensor_error_t error = IMG_SENSOR_ERROR_NONE;
    HAL_StatusTypeDef ret = HAL_OK;
    if (!ctx || !data || data_len <= 0) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    switch (ctx->hw_config.comm.bus) {
    case BUS_TYPE_I2C:
        ret = HAL_I2C_Mem_Write((I2C_HandleTypeDef *)ctx->hw_config.comm.bus_handler, ctx->hw_config.comm.i2c.address,
                                addr, ctx->hw_config.comm.i2c.address_size, data, (uint16_t)data_len, TIMEOUT);
        if (ret != HAL_OK) {
            error = IMG_SENSOR_ERROR_COMMUNICATION;
        }
        break;
    case BUS_TYPE_I3C:
    case BUS_TYPE_SPI:
        error = IMG_SENSOR_ERROR_NOT_IMPLEMENTED; // I3C and SPI write not implemented
        break;
    default:
        error = IMG_SENSOR_ERROR_UNKNOWN; // Invalid bus type
        break;
    }

    return error;
}

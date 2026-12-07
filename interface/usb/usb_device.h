/**
 ******************************************************************************
 * @file    usb_device.h
 * @author  IMD Software Team
 * @brief   Top-level USB CDC device initialization.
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

#ifndef USB_DEVICE_H
#define USB_DEVICE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "usbd_def.h"

/* Global USB device handle. */
extern USBD_HandleTypeDef hUsbDeviceHS;

/**
 * @brief  Initialize and start the USB CDC-ACM device.
 *         Builds the stack (Core + CDC class + media interface) and connects
 *         the device to the host. Call once, after HAL/clock init.
 * @retval USBD_OK on success, otherwise a USBD error code.
 */
uint8_t usb_device_cdc_init(void);

#ifdef __cplusplus
}
#endif

#endif /* USB_DEVICE_H */

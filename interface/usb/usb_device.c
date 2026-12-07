/**
 ******************************************************************************
 * @file    usb_device.c
 * @author  IMD Software Team
 * @brief   Top-level USB CDC device initialization.
 *
 *          Assembles the USB device stack:
 *            USBD_Init               -> bind descriptors + low-level (PCD) driver
 *            USBD_RegisterClass      -> attach the CDC-ACM class
 *            USBD_CDC_RegisterInterface -> attach the application media interface
 *            USBD_Start              -> connect to the host and start enumeration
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

/* Includes ------------------------------------------------------------------*/
#include "usb_device.h"
#include "usbd_cdc.h"
#include "usbd_cdc_if.h"
#include "usbd_core.h"
#include "usbd_desc.h"

/* Global USB device handle. */
USBD_HandleTypeDef hUsbDeviceHS;

uint8_t usb_device_cdc_init(void) {
    if (USBD_Init(&hUsbDeviceHS, &CDC_Desc, DEVICE_HS) != USBD_OK) {
        return (uint8_t)USBD_FAIL;
    }
    if (USBD_RegisterClass(&hUsbDeviceHS, &USBD_CDC) != USBD_OK) {
        return (uint8_t)USBD_FAIL;
    }
    if (USBD_CDC_RegisterInterface(&hUsbDeviceHS, &USBD_Interface_fops_HS) != USBD_OK) {
        return (uint8_t)USBD_FAIL;
    }
    if (USBD_Start(&hUsbDeviceHS) != USBD_OK) {
        return (uint8_t)USBD_FAIL;
    }

    return (uint8_t)USBD_OK;
}

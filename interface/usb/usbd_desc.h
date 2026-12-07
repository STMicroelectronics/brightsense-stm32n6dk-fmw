/**
 ******************************************************************************
 * @file    usbd_desc.h
 * @author  IMD Software Team
 * @brief   USB device descriptors for the CDC-ACM (virtual COM port) device.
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

#ifndef USBD_DESC_H
#define USBD_DESC_H

#ifdef __cplusplus
extern "C" {
#endif

#include "usbd_def.h"

/* USB device identifier passed to USBD_Init(). */
#define DEVICE_FS   0
#define DEVICE_HS   1

/* Descriptor callbacks table consumed by USBD_Init(). */
extern USBD_DescriptorsTypeDef CDC_Desc;

#ifdef __cplusplus
}
#endif

#endif /* USBD_DESC_H */

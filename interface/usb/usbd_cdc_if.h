/**
 ******************************************************************************
 * @file    usbd_cdc_if.h
 * @author  IMD Software Team
 * @brief   CDC-ACM media interface : bridges the CDC class to the application.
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

#ifndef USBD_CDC_IF_H
#define USBD_CDC_IF_H

#ifdef __cplusplus
extern "C" {
#endif

#include "usbd_cdc.h"

/* CDC media interface operations table, passed to USBD_CDC_RegisterInterface(). */
extern USBD_CDC_ItfTypeDef USBD_Interface_fops_HS;

/**
 * @brief  Queue a buffer for transmission to the host over the CDC IN endpoint.
 * @param  Buf  pointer to the data to send
 * @param  Len  number of bytes to send
 * @retval USBD_OK on success, USBD_BUSY if a transfer is still ongoing,
 *         USBD_FAIL otherwise (e.g. device not configured yet).
 */
uint8_t CDC_Transmit_HS(uint8_t *Buf, uint16_t Len);

#ifdef __cplusplus
}
#endif

#endif /* USBD_CDC_IF_H */

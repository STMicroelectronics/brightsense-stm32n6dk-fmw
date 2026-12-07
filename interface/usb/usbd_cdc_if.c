/**
 ******************************************************************************
 * @file    usbd_cdc_if.c
 * @author  IMD Software Team
 * @brief   CDC-ACM media interface : bridges the CDC class to the application.
 *
 *          Implements the five callbacks the CDC class invokes (Init / DeInit /
 *          Control / Receive / TransmitCplt) and a small CDC_Transmit_HS()
 *          helper used by the application to push bytes to the host. Incoming
 *          bytes are simply dropped here (re-armed for reception) since this
 *          first bring-up only sends.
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
#include "usbd_cdc_if.h"

/* USB device handle (defined in usb_device.c). */
extern USBD_HandleTypeDef hUsbDeviceHS;

/* Application buffers ------------------------------------------------------ */
#define APP_RX_DATA_SIZE CDC_DATA_HS_MAX_PACKET_SIZE
#define APP_TX_DATA_SIZE CDC_DATA_HS_MAX_PACKET_SIZE

static uint8_t UserRxBuffer[APP_RX_DATA_SIZE];
static uint8_t UserTxBuffer[APP_TX_DATA_SIZE];

/* Line coding kept in RAM so GET_LINE_CODING returns what the host last set. */
static USBD_CDC_LineCodingTypeDef LineCoding = {
    115200, /* bitrate */
    0x00,   /* stop bits: 1 */
    0x00,   /* parity: none */
    0x08    /* data bits: 8 */
};

/* Private function prototypes -----------------------------------------------*/
static int8_t CDC_Init_HS(void);
static int8_t CDC_DeInit_HS(void);
static int8_t CDC_Control_HS(uint8_t cmd, uint8_t *pbuf, uint16_t length);
static int8_t CDC_Receive_HS(uint8_t *pbuf, uint32_t *Len);
static int8_t CDC_TransmitCplt_HS(uint8_t *pbuf, uint32_t *Len, uint8_t epnum);

USBD_CDC_ItfTypeDef USBD_Interface_fops_HS = { CDC_Init_HS, CDC_DeInit_HS, CDC_Control_HS, CDC_Receive_HS,
                                               CDC_TransmitCplt_HS };

/* Private functions ---------------------------------------------------------*/

static int8_t CDC_Init_HS(void) {
    USBD_CDC_SetTxBuffer(&hUsbDeviceHS, UserTxBuffer, 0);
    USBD_CDC_SetRxBuffer(&hUsbDeviceHS, UserRxBuffer);
    return (int8_t)USBD_OK;
}

static int8_t CDC_DeInit_HS(void) {
    return (int8_t)USBD_OK;
}

static int8_t CDC_Control_HS(uint8_t cmd, uint8_t *pbuf, uint16_t length) {
    (void)length;

    switch (cmd) {
    case CDC_SET_LINE_CODING:
        LineCoding.bitrate = (uint32_t)(pbuf[0] | (pbuf[1] << 8) | (pbuf[2] << 16) | (pbuf[3] << 24));
        LineCoding.format = pbuf[4];
        LineCoding.paritytype = pbuf[5];
        LineCoding.datatype = pbuf[6];
        break;

    case CDC_GET_LINE_CODING:
        pbuf[0] = (uint8_t)(LineCoding.bitrate);
        pbuf[1] = (uint8_t)(LineCoding.bitrate >> 8);
        pbuf[2] = (uint8_t)(LineCoding.bitrate >> 16);
        pbuf[3] = (uint8_t)(LineCoding.bitrate >> 24);
        pbuf[4] = LineCoding.format;
        pbuf[5] = LineCoding.paritytype;
        pbuf[6] = LineCoding.datatype;
        break;

    case CDC_SEND_ENCAPSULATED_COMMAND:
    case CDC_GET_ENCAPSULATED_RESPONSE:
    case CDC_SET_COMM_FEATURE:
    case CDC_GET_COMM_FEATURE:
    case CDC_CLEAR_COMM_FEATURE:
    case CDC_SET_CONTROL_LINE_STATE:
    case CDC_SEND_BREAK:
    default:
        break;
    }

    return (int8_t)USBD_OK;
}

static int8_t CDC_Receive_HS(uint8_t *pbuf, uint32_t *Len) {
    (void)pbuf;
    (void)Len;

    /* Discard the received data and re-arm reception. */
    USBD_CDC_SetRxBuffer(&hUsbDeviceHS, UserRxBuffer);
    USBD_CDC_ReceivePacket(&hUsbDeviceHS);
    return (int8_t)USBD_OK;
}

static int8_t CDC_TransmitCplt_HS(uint8_t *pbuf, uint32_t *Len, uint8_t epnum) {
    (void)pbuf;
    (void)Len;
    (void)epnum;
    return (int8_t)USBD_OK;
}

uint8_t CDC_Transmit_HS(uint8_t *Buf, uint16_t Len) {
    USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef *)hUsbDeviceHS.pClassData;

    if (hcdc == NULL) {
        return (uint8_t)USBD_FAIL;
    }
    if (hcdc->TxState != 0U) {
        return (uint8_t)USBD_BUSY;
    }

    USBD_CDC_SetTxBuffer(&hUsbDeviceHS, Buf, Len);
    return USBD_CDC_TransmitPacket(&hUsbDeviceHS);
}

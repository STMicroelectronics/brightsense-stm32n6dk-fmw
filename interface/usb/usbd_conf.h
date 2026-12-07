/**
 ******************************************************************************
 * @file    usbd_conf.h
 * @author  IMD Software Team
 * @brief   Configuration of the ST USB Device library for this platform.
 *
 *          Provides the compile-time configuration consumed by the USB Device
 *          Core (number of interfaces / configurations, memory and debug
 *          macros). Adapted from the library template
 *          (Core/Inc/usbd_conf_template.h) for the STM32N6 + CDC-ACM use-case.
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

#ifndef USBD_CONF_H
#define USBD_CONF_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32n6xx_hal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Common config -------------------------------------------------------------*/
#define USBD_MAX_NUM_INTERFACES     2U  /* CDC = control interface + data interface */
#define USBD_MAX_NUM_CONFIGURATION  1U
#define USBD_MAX_STR_DESC_SIZ       512U
#define USBD_SELF_POWERED           1U
#define USBD_DEBUG_LEVEL            0U  /* 0 = no printf logging */
#define USBD_LPM_ENABLED            0U

/* CDC class config ----------------------------------------------------------*/
#define USBD_CDC_INTERVAL           2000U

/* Memory management : the library uses a static single-block allocator
 * (no heap). USBD_static_malloc returns a buffer large enough for the
 * active class handle (CDC). */
#define USBD_malloc         (void *)USBD_static_malloc
#define USBD_free           USBD_static_free
#define USBD_memset         memset
#define USBD_memcpy         memcpy
#define USBD_Delay          HAL_Delay

/* Debug macros (disabled, USBD_DEBUG_LEVEL == 0) ----------------------------*/
#define USBD_UsrLog(...)    do {} while (0)
#define USBD_ErrLog(...)    do {} while (0)
#define USBD_DbgLog(...)    do {} while (0)

/* Exported functions --------------------------------------------------------*/
void *USBD_static_malloc(uint32_t size);
void  USBD_static_free(void *p);

#ifdef __cplusplus
}
#endif

#endif /* USBD_CONF_H */

/**
 ******************************************************************************
 * @file    usbd_conf.c
 * @author  IMD Software Team
 * @brief   Low-level glue between the ST USB Device library and the STM32 HAL.
 *
 *          This is the "link layer" of the USB device stack: it maps the
 *          generic USBD_LL_* calls used by the Core onto the HAL PCD driver,
 *          and routes the HAL PCD interrupt callbacks back into the Core.
 *
 *          The CubeMX project no longer generates the USB peripheral init (no
 *          PCD handle, no HAL_PCD_MspInit, no MX_USB1_OTG_HS_PCD_Init), so this
 *          glue layer owns the complete USB low level: it declares the PCD
 *          handle (hpcd_USB_OTG_HS1) and provides HAL_PCD_MspInit() (which
 *          overrides the __weak HAL stub) to perform the STM32N6 OTG HS +
 *          embedded HS PHY power/clock/reset bring-up. The PCD is initialized
 *          with the OTG internal DMA DISABLED (slave / FIFO mode) so the CPU
 *          copies packets to/from the dedicated USB FIFO RAM, removing any
 *          DCache coherency concern (safest option for a CDC bring-up).
 *
 *          The only piece that must stay in the platform is the interrupt
 *          vector entry USB1_OTG_HS_IRQHandler() (in stm32n6xx_it.c), whose
 *          CubeMX USER CODE section simply forwards to
 *          HAL_PCD_IRQHandler(&hpcd_USB_OTG_HS1).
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
#include "usbd_cdc.h"
#include "usbd_core.h"

/* USB OTG HS PCD handle. Owned by this glue layer: the CubeMX project no longer
   generates the USB peripheral, so interface/usb is fully self-contained. */
PCD_HandleTypeDef hpcd_USB_OTG_HS1;

/* Platform error trap (defined in platform/FSBL/Core/Src/main.c). */
extern void Error_Handler(void);

/*============================================================================*/
/*  Low-level USB OTG HS + embedded HS PHY bring-up (MSP)                      */
/*============================================================================*/

/**
 * @brief  USB OTG HS MSP init: VDD33USB monitor, OTG/PHY clocks, reset sequence
 *         and HS PHY controller programming.
 *
 * This overrides the __weak HAL_PCD_MspInit and is invoked by HAL_PCD_Init().
 * On STM32N6 the HAL core init does NOT program the HS PHY controller, so the
 * full sequence below is mandatory for reliable High-Speed enumeration
 * (skipping it leaves the PHY marginal: it chirps HS but corrupts control
 * transfers -> Linux "device descriptor read/64, error -71").
 */
void HAL_PCD_MspInit(PCD_HandleTypeDef *hpcd) {
    if (hpcd->Instance != USB1_OTG_HS) {
        return;
    }

    /* Enable VDDUSB and wait for the VDD33USB independent voltage monitor to be
       ready: the HS PHY does not run reliably until VDD33USB is detected. */
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWREx_EnableVddUSBVMEN();
    while (__HAL_PWR_GET_FLAG(PWR_FLAG_USB33RDY)) {
    }
    HAL_PWREx_EnableVddUSB();

    /* OTG HS kernel clock = HSE direct (24 MHz). */
    RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = { 0 };
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_USBOTGHS1;
    PeriphClkInitStruct.UsbOtgHs1ClockSelection = RCC_USBOTGHS1CLKSOURCE_HSE_DIRECT;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK) {
        Error_Handler();
    }

    /* HS PHY1 reference clock source = HSE direct. */
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_USBPHY1;
    PeriphClkInitStruct.UsbPhy1ClockSelection = RCC_USBPHY1CLKSOURCE_HSE_DIRECT;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK) {
        Error_Handler();
    }

    __HAL_RCC_GPIOA_CLK_ENABLE();

    /* Force reset of the OTG HS controller and its embedded HS PHY, then select
       HSE/2 as the PHY reference clock before releasing the reset. */
    LL_AHB5_GRP1_ForceReset(0x00800000);
    __HAL_RCC_USB1_OTG_HS_FORCE_RESET();
    __HAL_RCC_USB1_OTG_HS_PHY_FORCE_RESET();

    LL_RCC_HSE_SelectHSEDiv2AsDiv2Clock();
    LL_AHB5_GRP1_ReleaseReset(0x00800000);

    /* OTG peripheral clock enable. */
    __HAL_RCC_USB1_OTG_HS_CLK_ENABLE();

    /* Few clock cycles required before accessing the USB PHY controller. */
    HAL_Delay(1);

    /* Program the HS PHY controller: FSEL = 24 MHz reference + enable PHY PLL. */
    USB1_HS_PHYC->USBPHYC_CR &= ~(0x7U << 0x4U);
    USB1_HS_PHYC->USBPHYC_CR |= (0x1U << 16) | (0x2U << 4) | (0x1U << 2) | 0x1U;

    __HAL_RCC_USB1_OTG_HS_PHY_RELEASE_RESET();

    /* Few clock cycles required before releasing the OTG reset. */
    HAL_Delay(1);

    __HAL_RCC_USB1_OTG_HS_RELEASE_RESET();

    /* PHY peripheral clock enable. */
    __HAL_RCC_USB1_OTG_HS_PHY_CLK_ENABLE();

    /* NVIC: enable the OTG HS global interrupt (forwarded by stm32n6xx_it.c). */
    HAL_NVIC_SetPriority(USB1_OTG_HS_IRQn, 7, 0);
    HAL_NVIC_EnableIRQ(USB1_OTG_HS_IRQn);
}

void HAL_PCD_MspDeInit(PCD_HandleTypeDef *hpcd) {
    if (hpcd->Instance != USB1_OTG_HS) {
        return;
    }
    __HAL_RCC_USB1_OTG_HS_CLK_DISABLE();
    __HAL_RCC_USB1_OTG_HS_PHY_CLK_DISABLE();
    HAL_PWREx_DisableVddUSB();
    HAL_NVIC_DisableIRQ(USB1_OTG_HS_IRQn);
}

/*============================================================================*/
/*  PCD HAL callbacks  ->  USB Device Core                                    */
/*============================================================================*/

void HAL_PCD_SetupStageCallback(PCD_HandleTypeDef *hpcd) {
    USBD_LL_SetupStage((USBD_HandleTypeDef *)hpcd->pData, (uint8_t *)hpcd->Setup);
}

void HAL_PCD_DataOutStageCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum) {
    USBD_LL_DataOutStage((USBD_HandleTypeDef *)hpcd->pData, epnum, hpcd->OUT_ep[epnum].xfer_buff);
}

void HAL_PCD_DataInStageCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum) {
    USBD_LL_DataInStage((USBD_HandleTypeDef *)hpcd->pData, epnum, hpcd->IN_ep[epnum].xfer_buff);
}

void HAL_PCD_SOFCallback(PCD_HandleTypeDef *hpcd) {
    USBD_LL_SOF((USBD_HandleTypeDef *)hpcd->pData);
}

void HAL_PCD_ResetCallback(PCD_HandleTypeDef *hpcd) {
    USBD_SpeedTypeDef speed = USBD_SPEED_FULL;

    switch (hpcd->Init.speed) {
    case PCD_SPEED_HIGH:
        speed = USBD_SPEED_HIGH;
        break;
    case PCD_SPEED_FULL:
        speed = USBD_SPEED_FULL;
        break;
    default:
        speed = USBD_SPEED_FULL;
        break;
    }

    USBD_LL_SetSpeed((USBD_HandleTypeDef *)hpcd->pData, speed);
    USBD_LL_Reset((USBD_HandleTypeDef *)hpcd->pData);
}

void HAL_PCD_SuspendCallback(PCD_HandleTypeDef *hpcd) {
    USBD_LL_Suspend((USBD_HandleTypeDef *)hpcd->pData);
}

void HAL_PCD_ResumeCallback(PCD_HandleTypeDef *hpcd) {
    USBD_LL_Resume((USBD_HandleTypeDef *)hpcd->pData);
}

void HAL_PCD_ISOOUTIncompleteCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum) {
    USBD_LL_IsoOUTIncomplete((USBD_HandleTypeDef *)hpcd->pData, epnum);
}

void HAL_PCD_ISOINIncompleteCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum) {
    USBD_LL_IsoINIncomplete((USBD_HandleTypeDef *)hpcd->pData, epnum);
}

void HAL_PCD_ConnectCallback(PCD_HandleTypeDef *hpcd) {
    USBD_LL_DevConnected((USBD_HandleTypeDef *)hpcd->pData);
}

void HAL_PCD_DisconnectCallback(PCD_HandleTypeDef *hpcd) {
    USBD_LL_DevDisconnected((USBD_HandleTypeDef *)hpcd->pData);
}

/*============================================================================*/
/*  USB Device Core  ->  PCD HAL                                              */
/*============================================================================*/

USBD_StatusTypeDef USBD_LL_Init(USBD_HandleTypeDef *pdev) {
    /* Cross-link the stack handle and the HAL PCD handle. */
    pdev->pData = &hpcd_USB_OTG_HS1;
    hpcd_USB_OTG_HS1.pData = pdev;

    hpcd_USB_OTG_HS1.Instance = USB1_OTG_HS;
    hpcd_USB_OTG_HS1.Init.dev_endpoints = 9;
    hpcd_USB_OTG_HS1.Init.speed = PCD_SPEED_HIGH;
    hpcd_USB_OTG_HS1.Init.phy_itface = USB_OTG_HS_EMBEDDED_PHY;
    hpcd_USB_OTG_HS1.Init.Sof_enable = DISABLE;
    hpcd_USB_OTG_HS1.Init.low_power_enable = DISABLE;
    hpcd_USB_OTG_HS1.Init.lpm_enable = DISABLE;
    hpcd_USB_OTG_HS1.Init.use_dedicated_ep1 = DISABLE;
    hpcd_USB_OTG_HS1.Init.vbus_sensing_enable = DISABLE;
    hpcd_USB_OTG_HS1.Init.use_external_vbus = DISABLE;
    hpcd_USB_OTG_HS1.Init.dma_enable = DISABLE; /* slave mode: no DCache concern */

    if (HAL_PCD_Init(&hpcd_USB_OTG_HS1) != HAL_OK) {
        return USBD_FAIL;
    }

    /* Dedicated USB FIFO RAM partition (values in 32-bit words, total <= 1024).
     *   RX     : shared by all OUT endpoints (EP0 OUT + CDC bulk OUT)
     *   TX EP0 : control IN
     *   TX EP1 : CDC bulk data IN
     *   TX EP2 : CDC command/notification interrupt IN */
    HAL_PCDEx_SetRxFiFo(&hpcd_USB_OTG_HS1, 0x200);
    HAL_PCDEx_SetTxFiFo(&hpcd_USB_OTG_HS1, 0, 0x10);
    HAL_PCDEx_SetTxFiFo(&hpcd_USB_OTG_HS1, 1, 0x10);
    HAL_PCDEx_SetTxFiFo(&hpcd_USB_OTG_HS1, 2, 0x20);

    return USBD_OK;
}

USBD_StatusTypeDef USBD_LL_DeInit(USBD_HandleTypeDef *pdev) {
    HAL_StatusTypeDef hal_status = HAL_PCD_DeInit(pdev->pData);
    return (hal_status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_Start(USBD_HandleTypeDef *pdev) {
    HAL_StatusTypeDef hal_status = HAL_PCD_Start(pdev->pData);
    return (hal_status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_Stop(USBD_HandleTypeDef *pdev) {
    HAL_StatusTypeDef hal_status = HAL_PCD_Stop(pdev->pData);
    return (hal_status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_OpenEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr, uint8_t ep_type, uint16_t ep_mps) {
    HAL_StatusTypeDef hal_status = HAL_PCD_EP_Open(pdev->pData, ep_addr, ep_mps, ep_type);
    return (hal_status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_CloseEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr) {
    HAL_StatusTypeDef hal_status = HAL_PCD_EP_Close(pdev->pData, ep_addr);
    return (hal_status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_FlushEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr) {
    HAL_StatusTypeDef hal_status = HAL_PCD_EP_Flush(pdev->pData, ep_addr);
    return (hal_status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_StallEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr) {
    HAL_StatusTypeDef hal_status = HAL_PCD_EP_SetStall(pdev->pData, ep_addr);
    return (hal_status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_ClearStallEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr) {
    HAL_StatusTypeDef hal_status = HAL_PCD_EP_ClrStall(pdev->pData, ep_addr);
    return (hal_status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

uint8_t USBD_LL_IsStallEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr) {
    PCD_HandleTypeDef *hpcd = (PCD_HandleTypeDef *)pdev->pData;

    if ((ep_addr & 0x80U) == 0x80U) {
        return hpcd->IN_ep[ep_addr & 0x7FU].is_stall;
    }
    return hpcd->OUT_ep[ep_addr & 0x7FU].is_stall;
}

USBD_StatusTypeDef USBD_LL_SetUSBAddress(USBD_HandleTypeDef *pdev, uint8_t dev_addr) {
    HAL_StatusTypeDef hal_status = HAL_PCD_SetAddress(pdev->pData, dev_addr);
    return (hal_status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_Transmit(USBD_HandleTypeDef *pdev, uint8_t ep_addr, uint8_t *pbuf, uint32_t size) {
    HAL_StatusTypeDef hal_status = HAL_PCD_EP_Transmit(pdev->pData, ep_addr, pbuf, size);
    return (hal_status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

USBD_StatusTypeDef USBD_LL_PrepareReceive(USBD_HandleTypeDef *pdev, uint8_t ep_addr, uint8_t *pbuf, uint32_t size) {
    HAL_StatusTypeDef hal_status = HAL_PCD_EP_Receive(pdev->pData, ep_addr, pbuf, size);
    return (hal_status == HAL_OK) ? USBD_OK : USBD_FAIL;
}

uint32_t USBD_LL_GetRxDataSize(USBD_HandleTypeDef *pdev, uint8_t ep_addr) {
    return HAL_PCD_EP_GetRxCount((PCD_HandleTypeDef *)pdev->pData, ep_addr);
}

/*============================================================================*/
/*  Static allocator + delay                                                  */
/*============================================================================*/

void *USBD_static_malloc(uint32_t size) {
    (void)size;
    /* Single static block, sized for the CDC class handle, 32-bit aligned. */
    static uint32_t mem[(sizeof(USBD_CDC_HandleTypeDef) / 4U) + 1U];
    return mem;
}

void USBD_static_free(void *p) {
    (void)p;
}

void USBD_LL_Delay(uint32_t Delay) {
    HAL_Delay(Delay);
}

/**
 ******************************************************************************
 * @file    interface_platform.c
 * @author  IMD Software Team
 * @brief   Platform interface: DCMIPP capture, display, external memory and
 *          event management.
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

#include "interface_platform.h"
#include "aps256xx.h"
#include "main.h"
#include "stm32n6xx_hal_dcmipp.h"
#include <stdint.h>

extern LTDC_HandleTypeDef hltdc;
extern DCMIPP_HandleTypeDef hdcmipp;

static volatile platform_event_t g_platform_evt;

void screen_start(void) {
    HAL_GPIO_WritePin(LCD_DE_GPIO_Port, LCD_DE_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(LCD_ONOFF_GPIO_Port, LCD_ONOFF_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(LCD_BL_CTRL_GPIO_Port, LCD_BL_CTRL_Pin, GPIO_PIN_SET);
}

void screen_security(void) {
    RIMC_MasterConfig_t RIMC_master = { 0 };
    RIMC_master.MasterCID = RIF_CID_1;
    RIMC_master.SecPriv = RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV;
    HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_LTDC1, &RIMC_master);
    HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_LTDC2, &RIMC_master);
    HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_LTDCL1, RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
    HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_LTDCL2, RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
}

void dcmipp_security(void) {
    RIMC_MasterConfig_t RIMC_master = { 0 };
    RIMC_master.MasterCID = RIF_CID_1;
    RIMC_master.SecPriv = RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV;
    HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_DCMIPP, &RIMC_master);
    HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_CSI, RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
    HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_DCMIPP, RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV);
}

/* The DCMIPP IP-Plug FIFO (640 x 64-bit words) is shared by 5 AXI clients. Reset split:
 * client1 (pipe0) 0..127, client2 (pipe1) 128..319, clients 3-4 (pipe1 2nd and 3rd planes)
 * 320..447, client5 (pipe2) 448..639. 1.5 KB is less than one RGB888 line: with the frame
 * buffers in PSRAM, write stalls (display reads) overflow pipe1 (PIPE1_OVR). Pipe1 only uses
 * single-plane formats, so it also takes the planar clients space, and the pipe2 space when
 * pipe2 is not used. */
interface_platform_error_t dcmipp_ipplug_config(bool pipe2_enabled) {
    DCMIPP_IPPlugConfTypeDef ipplug = {
        .Client = DCMIPP_CLIENT2,
        .MemoryPageSize = DCMIPP_MEMORY_PAGE_SIZE_256BYTES,
        .Traffic = DCMIPP_TRAFFIC_BURST_SIZE_128BYTES,
        .MaxOutstandingTransactions = DCMIPP_OUTSTANDING_TRANSACTION_NONE,
        .DPREGStart = 128U,
        .DPREGEnd = pipe2_enabled ? 447U : 639U,
        .WLRURatio = 1U,
    };

    if (HAL_DCMIPP_SetIPPlugConfig(&hdcmipp, &ipplug) != HAL_OK) {
        return INTERFACE_PLATFORM_ERROR;
    }
    return INTERFACE_PLATFORM_OK;
}

/* External PSRAM (AP Memory APS256XX on XSPI1) bring-up
 * --------------------------------------------------------------------------
 * Reproduces the STM32N6570-DK x-cube-isp BSP sequence
 * (BSP_XSPI_RAM_Init + BSP_XSPI_RAM_EnableMemoryMappedMode) using the official
 * ST aps256xx component driver (lib/stm32-aps256 submodule). The XSPI1
 * peripheral must already be initialized (MX_XSPI1_Init) before calling this.
 */
extern XSPI_HandleTypeDef hxspi1;

/* Mode-register programming values used by the DK BSP_XSPI_RAM_Init():
 *   MR0 = 0x30 : read latency 7  (up to 200 MHz)
 *   MR4 = 0x20 : write latency 7 (up to 200 MHz)
 *   MR8 = 0x40 : switch data bus to x16
 * Memory-mapped access uses (ReadLatency=7, WriteLatency=7, IOMode=x16, LinearBurst).
 */
#define EXT_MEM_MR0_READ_LATENCY_7  0x30U
#define EXT_MEM_MR4_WRITE_LATENCY_7 0x20U
#define EXT_MEM_MR8_X16_MODE        0x40U
#define EXT_MEM_READ_LATENCY_CODE   7U
#define EXT_MEM_WRITE_LATENCY_CODE  7U
#define EXT_MEM_IO_MODE_X16         1U
#define EXT_MEM_BURST_LINEAR        0U

/* Prescaler used while programming the PSRAM mode registers (x-cube-isp BSP
 * runs MX_XSPI_RAM_Init with ClockPrescaler = 3). */
#define EXT_MEM_INIT_PRESCALER 3U

/* Maximum nCS low time, so that the PSRAM can refresh its cells (x-cube-isp BSP value). */
#define EXT_MEM_REFRESH_US 2U

interface_platform_error_t start_enable_ext_mem(void) {
    /* The PSRAM I/Os (XSPI1 on VDDIO2) operate at 1.8V. The voltage rail is
     * enabled in HAL_MspInit (HAL_PWREx_EnableVddIO2) but its I/O range must
     * also be set to 1V8, otherwise the XSPI signal levels/timings are wrong
     * and memory accesses fail. Not emitted by CubeMX, so set it here. */
    HAL_PWREx_ConfigVddIORange(PWR_VDDIO2, PWR_VDDIO_RANGE_1V8);

    /* The CubeMX-generated MX_XSPI1_Init() leaves Refresh = 0 (auto-refresh
     * disabled). The APS256XX is a pseudo-static RAM: nCS must be released
     * periodically so that it can refresh its cells, otherwise written words
     * may read back corrupted. HAL_XSPI_Init() only programs the registers from
     * the reset state and XSPI1 is already initialized, so set the init
     * prescaler and the refresh directly. The refresh is computed for the final
     * memory clock (prescaler bypassed below). */
    {
        uint32_t hspi_clk = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_XSPI1);

        if (HAL_XSPI_SetClockPrescaler(&hxspi1, EXT_MEM_INIT_PRESCALER) != HAL_OK) {
            return INTERFACE_PLATFORM_ERROR;
        }
        hxspi1.Init.Refresh = ((hspi_clk / 1000000U) * EXT_MEM_REFRESH_US) - 4U;
        WRITE_REG(hxspi1.Instance->DCR4, hxspi1.Init.Refresh);
    }

    if (APS256XX_WriteReg(&hxspi1, 0, EXT_MEM_MR0_READ_LATENCY_7) != APS256XX_OK) {
        return INTERFACE_PLATFORM_ERROR;
    }
    if (APS256XX_WriteReg(&hxspi1, 4, EXT_MEM_MR4_WRITE_LATENCY_7) != APS256XX_OK) {
        return INTERFACE_PLATFORM_ERROR;
    }
    if (APS256XX_WriteReg(&hxspi1, 8, EXT_MEM_MR8_X16_MODE) != APS256XX_OK) {
        return INTERFACE_PLATFORM_ERROR;
    }

    /* Bypass the prescaler to run the memory at full speed. */
    if (HAL_XSPI_SetClockPrescaler(&hxspi1, 0) != HAL_OK) {
        return INTERFACE_PLATFORM_ERROR;
    }

    /* Enable memory-mapped access at 0x90000000 (x16, linear burst). */
    if (APS256XX_EnableMemoryMappedMode(&hxspi1, EXT_MEM_READ_LATENCY_CODE, EXT_MEM_WRITE_LATENCY_CODE,
                                        EXT_MEM_IO_MODE_X16, EXT_MEM_BURST_LINEAR) != APS256XX_OK) {
        return INTERFACE_PLATFORM_ERROR;
    }

    return INTERFACE_PLATFORM_OK;
}

// call back
typedef struct cam_evt {
    uint32_t csi_SOF_count;
    uint32_t csi_EOF_count;
    uint32_t pipe_vsync_count;
    uint32_t pipe_frame_count;
    uint32_t frame_count[3];
} cam_evt_t;
volatile cam_evt_t c_evt;

#define MAX_VSYNC_CALLBACKS 8

static void (*vsync_callbacks[MAX_VSYNC_CALLBACKS])(uint32_t) = { 0 };
static void (*frame_callbacks[MAX_VSYNC_CALLBACKS])(uint32_t) = { 0 };

interface_platform_error_t interface_subscribe_callback_DCMIPP_VsyncEventCallback(void (*callback)(uint32_t)) {
    if (!callback) {
        return INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER;
    }
    for (int i = 0; i < MAX_VSYNC_CALLBACKS; i++) {
        if (vsync_callbacks[i] == NULL) {
            vsync_callbacks[i] = callback;
            return INTERFACE_PLATFORM_OK;
        }
    }
    return INTERFACE_PLATFORM_ERROR; // No space left
}

interface_platform_error_t interface_subscribe_callback_DCMIPP_FrameEventCallback(void (*callback)(uint32_t)) {
    if (!callback) {
        return INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER;
    }
    for (int i = 0; i < MAX_VSYNC_CALLBACKS; i++) {
        if (frame_callbacks[i] == NULL) {
            frame_callbacks[i] = callback;
            return INTERFACE_PLATFORM_OK;
        }
    }
    return INTERFACE_PLATFORM_ERROR; // No space left
}

void HAL_DCMIPP_CSI_LineErrorCallback(DCMIPP_HandleTypeDef *phdcmipp, uint32_t VirtualChannel) {
    (void)phdcmipp;
    (void)VirtualChannel;
    //  Error_Handler();
}

void HAL_DCMIPP_CSI_StartOfFrameEventCallback(DCMIPP_HandleTypeDef *phdcmipp, uint32_t VirtualChannel) {
    (void)phdcmipp;
    (void)VirtualChannel;
    c_evt.csi_SOF_count++;
}

void HAL_DCMIPP_CSI_EndOfFrameEventCallback(DCMIPP_HandleTypeDef *phdcmipp, uint32_t VirtualChannel) {
    (void)phdcmipp;
    (void)VirtualChannel;
    c_evt.csi_EOF_count++;
}

void HAL_DCMIPP_PIPE_VsyncEventCallback(DCMIPP_HandleTypeDef *phdcmipp, uint32_t Pipe) {
    (void)phdcmipp;
    (void)Pipe;
    c_evt.pipe_vsync_count++;
    for (int i = 0; i < MAX_VSYNC_CALLBACKS; i++) {
        if (vsync_callbacks[i]) {
            vsync_callbacks[i](Pipe);
        }
    }
}

void HAL_DCMIPP_PIPE_FrameEventCallback(DCMIPP_HandleTypeDef *phdcmipp, uint32_t Pipe) {
    (void)phdcmipp;
    (void)Pipe;
    c_evt.pipe_frame_count++;
    c_evt.frame_count[Pipe]++;
    for (int i = 0; i < MAX_VSYNC_CALLBACKS; i++) {
        if (frame_callbacks[i]) {
            frame_callbacks[i](Pipe);
        }
    }
    if (Pipe == 0) {
        g_platform_evt |= PLATFORM_EVENT_FRAME_PIPE0;
    } else if (Pipe == 1) {
        g_platform_evt |= PLATFORM_EVENT_FRAME_PIPE1;
    } else if (Pipe == 2) {
        g_platform_evt |= PLATFORM_EVENT_FRAME_PIPE2;
    }
}

void HAL_DCMIPP_PIPE_ErrorCallback(DCMIPP_HandleTypeDef *phdcmipp, uint32_t Pipe) {
    (void)phdcmipp;
    (void)Pipe;
    Error_Handler();
}

interface_platform_error_t interface_platform_dcmipp_start(interface_platform_dcmipp_conf_t *conf) {

    DCMIPP_CSI_PIPE_ConfTypeDef pCSI_PipeConfig = { 0 };
    DCMIPP_CSI_ConfTypeDef pCSI_Config = { 0 };
    DCMIPP_PipeConfTypeDef pPipeConfig = { 0 };

    if (!conf) {
        return INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER;
    }
    hdcmipp.Instance = DCMIPP;
    if (HAL_DCMIPP_Init(&hdcmipp) != HAL_OK) {
        return INTERFACE_PLATFORM_ERROR;
    }
    if (dcmipp_ipplug_config(conf->pipe[2].enable) != INTERFACE_PLATFORM_OK) {
        return INTERFACE_PLATFORM_ERROR;
    }

    pCSI_Config.PHYBitrate = conf->csi.bitrate;
    pCSI_Config.DataLaneMapping = conf->csi.lane_mapping;
    pCSI_Config.NumberOfLanes = conf->csi.lane_number;
    if (HAL_DCMIPP_CSI_SetConfig(&hdcmipp, &pCSI_Config) != HAL_OK) {
        return INTERFACE_PLATFORM_ERROR;
    }

    for (uint32_t i = 0; i < 3; i++) {
        if (conf->pipe[i].enable) {
            pCSI_PipeConfig.DataTypeMode = DCMIPP_DTMODE_DTIDA;
            pCSI_PipeConfig.DataTypeIDA = conf->pipe[i].data_type;
            pCSI_PipeConfig.DataTypeIDB = 0;
            if (HAL_DCMIPP_CSI_PIPE_SetConfig(&hdcmipp, i, &pCSI_PipeConfig) != HAL_OK) {
                return INTERFACE_PLATFORM_ERROR;
            }

            pPipeConfig.FrameRate = conf->pipe[i].frame_sampling_rate;
            pPipeConfig.PixelPipePitch = conf->pipe[i].line_length;
            pPipeConfig.PixelPackerFormat = conf->pipe[i].pixel_format;
            if (HAL_DCMIPP_PIPE_SetConfig(&hdcmipp, i, &pPipeConfig) != HAL_OK) {
                return INTERFACE_PLATFORM_ERROR;
            }
        }
    }
    dcmipp_security();

    if (HAL_DCMIPP_CSI_SetVCConfig(&hdcmipp, conf->csi.virtual_channel, conf->csi.datatype_format) != HAL_OK) {
        return INTERFACE_PLATFORM_ERROR;
    }

    for (uint32_t i = 0; i < 3; i++) {
        if (conf->pipe[i].enable) {
            if (HAL_DCMIPP_CSI_PIPE_Start(&hdcmipp, i, conf->csi.virtual_channel,
                                          (uint32_t)conf->pipe[i].frame_buffer_address,
                                          DCMIPP_MODE_CONTINUOUS) != HAL_OK) {
                return INTERFACE_PLATFORM_ERROR;
            }
        }
    }

    return INTERFACE_PLATFORM_OK;
}
interface_platform_error_t interface_platform_dcmipp_stop(interface_platform_dcmipp_conf_t *conf) {
    return INTERFACE_PLATFORM_ERROR_NOT_IMPLEMENTED;
}

interface_platform_error_t interface_platform_screen_set_framebuffer_address(interface_platform_screen_conf_t *ctx,
                                                                             uint32_t layer_index, uint32_t *address) {
    if (!ctx || !address) {
        return INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER;
    }
    if (layer_index >= 2) {
        return INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER;
    }
    ctx->layer[layer_index].framebuffer_address = address;
    return INTERFACE_PLATFORM_OK;
}
interface_platform_error_t interface_platform_screen_start(interface_platform_screen_conf_t *ctx) {

    LTDC_LayerCfgTypeDef pLayerCfg = { 0 };

    uint32_t lcd_hsync = 8;
    uint32_t lcd_hbp = 16;
    uint32_t lcd_hfp = 16;
    uint32_t lcd_vsync = 2;
    uint32_t lcd_vbp = 8;
    uint32_t lcd_vfp = 8;
    uint32_t lcd_active_w = ctx->width;
    uint32_t lcd_active_h = ctx->height;

    if (ctx->started) {
        return INTERFACE_PLATFORM_ERROR; // already started
    }

    if (!ctx) {
        return INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER;
    }
    hltdc.Instance = LTDC;
    hltdc.Init.HSPolarity = LTDC_HSPOLARITY_AL;
    hltdc.Init.VSPolarity = LTDC_VSPOLARITY_AL;
    hltdc.Init.DEPolarity = LTDC_DEPOLARITY_AL;
    hltdc.Init.PCPolarity = LTDC_PCPOLARITY_IPC;
    hltdc.Init.HorizontalSync = lcd_hsync - 1;
    hltdc.Init.VerticalSync = lcd_vsync - 1;
    hltdc.Init.AccumulatedHBP = lcd_hsync + lcd_hbp - 1;
    hltdc.Init.AccumulatedVBP = lcd_vsync + lcd_vbp - 1;
    hltdc.Init.AccumulatedActiveW = lcd_hsync + lcd_hbp + lcd_active_w - 1;
    hltdc.Init.AccumulatedActiveH = lcd_vsync + lcd_vbp + lcd_active_h - 1;
    hltdc.Init.TotalWidth = lcd_hsync + lcd_hbp + lcd_active_w + lcd_hfp - 1;
    hltdc.Init.TotalHeigh = lcd_vsync + lcd_vbp + lcd_active_h + lcd_vfp - 1;
    hltdc.Init.Backcolor.Blue = 0;
    hltdc.Init.Backcolor.Green = 0x0;
    hltdc.Init.Backcolor.Red = 0;
    if (HAL_LTDC_Init(&hltdc) != HAL_OK) {
        Error_Handler();
    }
    for (int i = 0; i < 2; i++) {
        if (ctx->layer[i].enable) {
            /* Configure the Layer */
            pLayerCfg.WindowX0 = ctx->layer[i].x_offset;
            pLayerCfg.WindowX1 = ctx->layer[i].x_offset + ctx->layer[i].width;
            pLayerCfg.WindowY0 = ctx->layer[i].y_offset;
            pLayerCfg.WindowY1 = ctx->layer[i].y_offset + ctx->layer[i].height;
            switch (ctx->layer[i].pixel_format) {
            case INTERFACE_SCREEN_PIXEL_FORMAT_RGB565:
                pLayerCfg.PixelFormat = LTDC_PIXEL_FORMAT_RGB565;
                break;
            case INTERFACE_SCREEN_PIXEL_FORMAT_RGB888:
                pLayerCfg.PixelFormat = LTDC_PIXEL_FORMAT_RGB888;
                break;
            case INTERFACE_SCREEN_PIXEL_FORMAT_ARGB8888:
                pLayerCfg.PixelFormat = LTDC_PIXEL_FORMAT_ARGB8888;
                break;
            case INTERFACE_SCREEN_PIXEL_FORMAT_L8:
                pLayerCfg.PixelFormat = LTDC_PIXEL_FORMAT_L8;
                break;
            default:
                return INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER; // Unsupported pixel format
            }

            pLayerCfg.Alpha = 255;
            pLayerCfg.Alpha0 = 0;
            pLayerCfg.BlendingFactor1 = LTDC_BLENDING_FACTOR1_PAxCA;
            pLayerCfg.BlendingFactor2 = LTDC_BLENDING_FACTOR2_PAxCA;
            pLayerCfg.FBStartAdress = (uint32_t)ctx->layer[i].framebuffer_address;
            pLayerCfg.ImageWidth = ctx->layer[i].width;
            pLayerCfg.ImageHeight = ctx->layer[i].height;
            pLayerCfg.Backcolor.Blue = 0;
            pLayerCfg.Backcolor.Green = 0;
            pLayerCfg.Backcolor.Red = 0;
            if (HAL_LTDC_ConfigLayer(&hltdc, &pLayerCfg, i) != HAL_OK) {
                Error_Handler();
            }
        }
    }
    screen_security();
    screen_start();
    ctx->started = true;
    return INTERFACE_PLATFORM_OK;
}
interface_platform_error_t interface_platform_screen_stop(interface_platform_screen_conf_t *ctx) {
    (void)ctx;
    return INTERFACE_PLATFORM_ERROR_NOT_IMPLEMENTED;
}

static int _timeout_expire(uint32_t to_start, uint32_t to_value) {
    uint64_t currentlong = HAL_GetTick();
    uint32_t current = (uint32_t)currentlong;

    return current >= to_start ? (current - to_start) >= to_value : (current + (0xffffffff - to_start) + 1) >= to_value;
}

interface_platform_error_t platform_wait_for_event(platform_event_t event, uint32_t timeout_ms) {
    interface_platform_error_t res = INTERFACE_PLATFORM_OK;
    uint64_t to_startlong = HAL_GetTick();
    uint32_t to_start = (uint32_t)to_startlong;
    while (!(event & g_platform_evt) && !_timeout_expire(to_start, timeout_ms))
        ;

    if (!(event & g_platform_evt)) {
        res = INTERFACE_PLATFORM_ERROR_TIMEOUT;
    }
    return res;
}

interface_platform_error_t platform_acknowledge_event(platform_event_t event) {
    interface_platform_error_t res = INTERFACE_PLATFORM_OK;
    switch (event) {
    case PLATFORM_EVENT_FRAME_PIPE0:
        g_platform_evt &= ~PLATFORM_EVENT_FRAME_PIPE0;
        break;
    case PLATFORM_EVENT_FRAME_PIPE1:
        g_platform_evt &= ~PLATFORM_EVENT_FRAME_PIPE1;
        break;
    case PLATFORM_EVENT_FRAME_PIPE2:
        g_platform_evt &= ~PLATFORM_EVENT_FRAME_PIPE2;
        break;
    default:
        res = INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER;
        break;
    }

    return res;
}

interface_platform_error_t platform_get_event_status(platform_event_t event, bool *active) {
    *active = (g_platform_evt & event) ? true : false;
    return INTERFACE_PLATFORM_OK;
}

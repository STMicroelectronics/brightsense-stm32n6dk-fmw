/**
 ******************************************************************************
 * @file    interface_platform.h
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

#ifndef INTERFACE_PLATFORM_H
#define INTERFACE_PLATFORM_H


#include <stdbool.h>
#include <stdint.h>
#include <string.h>


typedef enum {
    INTERFACE_PLATFORM_OK = 0,
    INTERFACE_PLATFORM_ERROR = 1,
    INTERFACE_PLATFORM_ERROR_NOT_IMPLEMENTED = 2,
    INTERFACE_PLATFORM_ERROR_INVALID_PARAMETER = 3,
    INTERFACE_PLATFORM_ERROR_TIMEOUT = 4,
} interface_platform_error_t;




typedef struct{
    uint32_t bitrate; // e.g., 1.5 Gbps, 2.5 Gbps, etc.
    uint8_t virtual_channel; // e.g., 0 for main channel, 1 for secondary channel
    uint32_t datatype_format; // e.g., RAW8, RAW10, etc.
    uint32_t lane_mapping;
    uint32_t lane_number;
} interface_platform_csi_conf_t;

typedef struct {
    bool enable; // e.g., true or false
    uint8_t data_type;
    uint32_t frame_sampling_rate; // e.g., all, 1/2, 1/4, etc.
    uint32_t line_length; // aka stride in bytes, must be multiple of 16
    uint32_t pixel_format; // e.g., RGB, YUV, etc.
    uint32_t frame_buffer_address;
}interface_platform_dcmipp_pipe_conf_t;

typedef struct {
    interface_platform_csi_conf_t csi;
    interface_platform_dcmipp_pipe_conf_t pipe[3];
}interface_platform_dcmipp_conf_t;

typedef enum{
    INTERFACE_SCREEN_PIXEL_FORMAT_RGB565,
    INTERFACE_SCREEN_PIXEL_FORMAT_RGB888,
    INTERFACE_SCREEN_PIXEL_FORMAT_ARGB8888,
    INTERFACE_SCREEN_PIXEL_FORMAT_L8,
}interface_platform_screen_pixel_format_t;

typedef struct {
    bool enable;
    uint32_t x_offset;
    uint32_t y_offset;
    uint32_t width;
    uint32_t height;
    interface_platform_screen_pixel_format_t pixel_format;
    uint32_t *framebuffer_address;
} inteface_platform_screen_layer_conf_t;

typedef struct {
    bool started;
    uint32_t width;
    uint32_t height;
    inteface_platform_screen_layer_conf_t layer[2]; // assume max 2 layers
} interface_platform_screen_conf_t;


void screen_start(void);
void screen_security(void);
void dcmipp_security(void);

/**
 * @brief  Size the DCMIPP AXI write FIFOs (IP-Plug) for frame buffers in external PSRAM.
 *
 * Gives pipe1 all the FIFO space not used by pipe0 (and by pipe2 when enabled).
 * Call after HAL_DCMIPP_Init() and before starting the pipes.
 *
 * @param  pipe2_enabled true if pipe2 is used, so that its FIFO is preserved.
 * @retval INTERFACE_PLATFORM_OK on success, an error code otherwise.
 */
interface_platform_error_t dcmipp_ipplug_config(bool pipe2_enabled);

/**
 * @brief  Bring up the on-board external PSRAM (AP Memory APS256XX on XSPI1) and
 *         map it at 0x90000000.
 *
 * Reproduces the STM32N6570-DK BSP sequence (BSP_XSPI_RAM_Init +
 * BSP_XSPI_RAM_EnableMemoryMappedMode): configures the PSRAM mode registers
 * (read/write latency, x16 mode), bypasses the XSPI prescaler and enables
 * memory-mapped mode. The XSPI1 peripheral must already be initialized
 * (MX_XSPI1_Init) before calling this function.
 *
 * @retval INTERFACE_PLATFORM_OK on success, an error code otherwise.
 */
interface_platform_error_t start_enable_ext_mem(void);

interface_platform_error_t interface_subscribe_callback_DCMIPP_VsyncEventCallback(void (*callback)(uint32_t));
interface_platform_error_t interface_subscribe_callback_DCMIPP_FrameEventCallback(void (*callback)(uint32_t));


interface_platform_error_t interface_platform_dcmipp_start(interface_platform_dcmipp_conf_t *conf);
interface_platform_error_t interface_platform_dcmipp_stop(interface_platform_dcmipp_conf_t *conf);

interface_platform_error_t interface_platform_screen_set_framebuffer_address(interface_platform_screen_conf_t *ctx, uint32_t layer_index, uint32_t *address);
interface_platform_error_t interface_platform_screen_start(interface_platform_screen_conf_t *ctx);
interface_platform_error_t interface_platform_screen_stop(interface_platform_screen_conf_t *ctx);


typedef enum {
    PLATFORM_NONE_EVT = 0,
    PLATFORM_EVENT_FRAME_PIPE0 = 1,
    PLATFORM_EVENT_FRAME_PIPE1 = 2,
    PLATFORM_EVENT_FRAME_PIPE2 = 4,
    // Add more events as needed
} platform_event_t;

interface_platform_error_t platform_wait_for_event(platform_event_t event, uint32_t timeout_ms);
interface_platform_error_t platform_acknowledge_event(platform_event_t event);
interface_platform_error_t platform_get_event_status(platform_event_t event, bool *active);


#endif // INTERFACE_PLATFORM_H

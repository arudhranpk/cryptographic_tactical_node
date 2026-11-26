/**
 * @file NEOM8N.h
 * @brief High-reliability GNSS driver for STM32 HAL.
 * Inspired by SimpleMethod/STM32-GNSS, MaJerle DMA architectures, and kosma/minmea.
 * Features:
 *  - High-capacity 1024-byte DMA idle-line reception buffer
 *  - Strict XOR NMEA checksum verification
 *  - Multi-constellation talker support ($..GGA, $..RMC)
 *  - Double-precision coordinate conversions preventing floating-point drift
 *  - Single-authority 3D fix validation with persistent coordinate caching
 */

#ifndef SRC_DRIVERS_NEOM8N_NEOM8N_H_
#define SRC_DRIVERS_NEOM8N_NEOM8N_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define NEOM8N_BUFFER_SIZE         1024
#define NEOM8N_LINE_MAX            128

/**
 * @brief Navigation and telemetry data structure.
 */
typedef struct {
    // Core Position & Dynamics
    float    latitude;          // Decimal degrees (e.g. 12.972651f)
    float    longitude;         // Decimal degrees (e.g. 79.162437f)
    float    altitude;          // Altitude in meters above MSL
    float    speed_kmh;         // Ground speed in km/h (deadband filtered)
    float    course_deg;        // Track angle in degrees
    
    // Fix Quality & Satellites
    uint8_t  fix_status;        // 0 = No Fix, 1 = 3D Fix, 2 = DGPS, 4 = RTK Fixed
    uint8_t  satellites;        // Satellites tracked
    float    hdop;              // Horizontal Dilution of Precision
    uint8_t  has_fix;           // 1 when valid 3D lock acquired, 0 otherwise

    // UTC Date & Time
    uint8_t  hour;
    uint8_t  minute;
    uint8_t  second;
    uint8_t  day;
    uint8_t  month;
    uint16_t year;
} GPS_NavData_t;

/**
 * @brief NEO-M8N Driver Handle
 */
typedef struct {
    UART_HandleTypeDef *huart;
    uint8_t             rawBuffer[NEOM8N_BUFFER_SIZE];
    GPS_NavData_t       nav;

    // Internal line assembly state machine
    char                line_buf[NEOM8N_LINE_MAX];
    uint16_t            line_idx;
    uint8_t             in_line;
} NEOM8N_Handle_t;

/* Public API */
HAL_StatusTypeDef NEOM8N_Init(NEOM8N_Handle_t *neo);
HAL_StatusTypeDef NEOM8N_ReadRaw(NEOM8N_Handle_t *neo);
void              NEOM8N_ProcessBuffer(NEOM8N_Handle_t *neo, uint8_t *data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* SRC_DRIVERS_NEOM8N_NEOM8N_H_ */

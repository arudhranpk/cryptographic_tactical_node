#ifndef SRC_DRIVERS_WS2812_WS2812_H_
#define SRC_DRIVERS_WS2812_WS2812_H_

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

// --- Comprehensive Color Table (Format: 0xRRGGBB) ---
#define COLOR_BLACK       0x000000
#define COLOR_WHITE       0xFFFFFF

#define COLOR_RED         0xFF0000
#define COLOR_GREEN       0x00FF00
#define COLOR_BLUE        0x0000FF

#define COLOR_YELLOW      0xFFFF00
#define COLOR_CYAN        0x00FFFF
#define COLOR_MAGENTA     0xFF00FF
#define COLOR_ORANGE      0xFF8000
#define COLOR_PURPLE      0x800080
#define COLOR_INDIGO      0x4B0082
#define COLOR_PINK        0xFFC0CB
#define COLOR_VIOLET      0x8A2BE2
#define COLOR_TURQUOISE   0x40E0D0
#define COLOR_LIME        0x00FF80
#define COLOR_GOLD        0xFFD700
#define COLOR_TEAL        0x008080
#define COLOR_CORAL       0xFF7F50
#define COLOR_AMBER       0xFFBF00
#define COLOR_AQUA        0x00FFFF

// Status Indicators
#define COLOR_STATUS_OK         COLOR_GREEN
#define COLOR_STATUS_WARN       COLOR_ORANGE
#define COLOR_STATUS_ERROR      COLOR_RED
#define COLOR_STATUS_SEARCHING  COLOR_BLUE
#define COLOR_STATUS_LORA       COLOR_MAGENTA
#define COLOR_STATUS_SE050      COLOR_CYAN

// Timing for 800 kHz WS2812 at 100MHz APB1 timer clock (Period / ARR = 124):
//   Period = 125 ticks = 1.25 µs
//   Duty 0 (~32% duty = 0.40 µs): 40
//   Duty 1 (~64% duty = 0.80 µs): 80
#define WS2812_DUTY_0     40
#define WS2812_DUTY_1     80
#define WS2812_RESET_BITS 250

typedef struct
{
    TIM_HandleTypeDef *htim;     // Pointer to Timer handle (e.g., &htim3)
    uint32_t TIM_CHANNEL;        // Timer Channel (e.g., TIM_CHANNEL_4)
    
    // Buffer: (24 bits data) + 250 reset "zeros"
    uint16_t pwmData[24 + WS2812_RESET_BITS];
    uint8_t brightness;          // Global brightness (0-255)
    uint32_t currentColor;       // Currently active color (0xRRGGBB)
} WS2812_Handle_t;

// Function Prototypes
HAL_StatusTypeDef WS2812_Init(WS2812_Handle_t *led);
void WS2812_SetColor(WS2812_Handle_t *led, uint32_t color);
void WS2812_SetRGB(WS2812_Handle_t *led, uint8_t r, uint8_t g, uint8_t b);
void WS2812_SetBrightness(WS2812_Handle_t *led, uint8_t brightness);
uint32_t WS2812_Wheel(uint8_t wheelPos);
void WS2812_Clear(WS2812_Handle_t *led);
HAL_StatusTypeDef WS2812_Send(WS2812_Handle_t *led);
uint8_t WS2812_IsBusy(void);

#endif /* SRC_DRIVERS_WS2812_WS2812_H_ */

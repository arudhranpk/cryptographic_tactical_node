#include "WS2812.h"

// Variable to track if DMA is currently sending data
static volatile uint8_t isSending = 0;

HAL_StatusTypeDef WS2812_Init(WS2812_Handle_t *led)
{
    if (!led)
        return HAL_ERROR;

    if (led->brightness == 0)
    {
        led->brightness = 40; // Default ~16% brightness (prevents blinding glare & high current)
    }
    led->currentColor = COLOR_BLACK;

    // 1. Set the 24 bits of color data to logic "0"
    for (int i = 0; i < 24; i++)
    {
        led->pwmData[i] = WS2812_DUTY_0;
    }

    // 2. Set the reset bits to absolute 0 (0% duty cycle)
    for (int i = 24; i < (24 + WS2812_RESET_BITS); i++)
    {
        led->pwmData[i] = 0;
    }

    return HAL_OK;
}

void WS2812_SetRGB(WS2812_Handle_t *led, uint8_t r, uint8_t g, uint8_t b)
{
    if (!led)
        return;

    led->currentColor = ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;

    // Apply brightness scaling
    if (led->brightness > 0 && led->brightness < 255)
    {
        r = (uint8_t)(((uint16_t)r * led->brightness) / 255);
        g = (uint8_t)(((uint16_t)g * led->brightness) / 255);
        b = (uint8_t)(((uint16_t)b * led->brightness) / 255);
    }
    else if (led->brightness == 0)
    {
        r = 0;
        g = 0;
        b = 0;
    }

    uint32_t pos = 0;

    // WS2812 expects data in GRB order (Green-Red-Blue)
    // GREEN (8 bits, MSB first)
    for (int i = 7; i >= 0; i--)
    {
        led->pwmData[pos++] = (g & (1 << i)) ? WS2812_DUTY_1 : WS2812_DUTY_0;
    }

    // RED (8 bits, MSB first)
    for (int i = 7; i >= 0; i--)
    {
        led->pwmData[pos++] = (r & (1 << i)) ? WS2812_DUTY_1 : WS2812_DUTY_0;
    }

    // BLUE (8 bits, MSB first)
    for (int i = 7; i >= 0; i--)
    {
        led->pwmData[pos++] = (b & (1 << i)) ? WS2812_DUTY_1 : WS2812_DUTY_0;
    }
}

void WS2812_SetColor(WS2812_Handle_t *led, uint32_t color)
{
    uint8_t r = (color >> 16) & 0xFF;
    uint8_t g = (color >> 8) & 0xFF;
    uint8_t b = color & 0xFF;
    WS2812_SetRGB(led, r, g, b);
}

void WS2812_SetBrightness(WS2812_Handle_t *led, uint8_t brightness)
{
    if (!led)
        return;
    led->brightness = brightness;
    WS2812_SetColor(led, led->currentColor);
}

uint32_t WS2812_Wheel(uint8_t wheelPos)
{
    wheelPos = 255 - wheelPos;
    if (wheelPos < 85)
    {
        return ((uint32_t)(255 - wheelPos * 3) << 16) | ((uint32_t)0 << 8) | (wheelPos * 3);
    }
    if (wheelPos < 170)
    {
        wheelPos -= 85;
        return ((uint32_t)0 << 16) | ((uint32_t)(wheelPos * 3) << 8) | (255 - wheelPos * 3);
    }
    wheelPos -= 170;
    return ((uint32_t)(wheelPos * 3) << 16) | ((uint32_t)(255 - wheelPos * 3) << 8) | 0;
}

void WS2812_Clear(WS2812_Handle_t *led)
{
    WS2812_SetColor(led, COLOR_BLACK);
}

HAL_StatusTypeDef WS2812_Send(WS2812_Handle_t *led)
{
    if (!led || !led->htim)
        return HAL_ERROR;

    if (isSending)
        return HAL_BUSY;

    isSending = 1;

    uint32_t totalLen = 24 + WS2812_RESET_BITS;

    __HAL_TIM_SET_COUNTER(led->htim, 0);

    if (HAL_TIM_PWM_Start_DMA(led->htim, led->TIM_CHANNEL, (uint32_t *)led->pwmData, totalLen) != HAL_OK)
    {
        isSending = 0;
        return HAL_ERROR;
    }

    return HAL_OK;
}

uint8_t WS2812_IsBusy(void)
{
    return isSending;
}

// Global Callback: Stops the timer when DMA transfer is finished
void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM3)
    {
        HAL_TIM_PWM_Stop_DMA(htim, TIM_CHANNEL_4);
        isSending = 0; // Clears the busy flag so future sends succeed
    }
}

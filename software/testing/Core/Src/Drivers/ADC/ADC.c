#include "ADC.h"

HAL_StatusTypeDef ADC_init(ADC_Handle_t *adc)
{
    if (adc == NULL) return HAL_ERROR;
    adc->multiplier = (VREF / MAX_ADC) * DIVIDER_RATIO;
    
    return HAL_OK;
}

HAL_StatusTypeDef ADC_read_voltage(ADC_Handle_t *adc)
{
    HAL_ADC_Start(adc->hadc);
    HAL_ADC_PollForConversion(adc->hadc, 50);
    adc->voltage = (float)(HAL_ADC_GetValue(adc->hadc) * adc->multiplier);

    return HAL_OK;
}
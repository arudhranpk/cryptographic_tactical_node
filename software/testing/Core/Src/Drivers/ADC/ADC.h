#ifndef SRC_DRIVERS_ADC_ADC_H_
#define SRC_DRIVERS_ADC_ADC_H_

#include "stm32f4xx_hal.h"

#define VREF            3.3f
#define MAX_ADC         4095.0f
#define R1              3.3e4f
#define R2              5.1e3f
#define DIVIDER_RATIO   ((R1 + R2) / R2)

typedef struct{
    ADC_HandleTypeDef *hadc;
    float multiplier; 
    float voltage;
}ADC_Handle_t;


HAL_StatusTypeDef ADC_init(ADC_Handle_t *adc);
HAL_StatusTypeDef ADC_read_voltage(ADC_Handle_t *adc);

#endif /* SRC_DRIVERS_ADC_ADC_H_ */

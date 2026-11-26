/**
 * @file E32_900T20D.c
 * @brief Driver for E32-900T20D LoRa module
 */

#include "E32_900T20D.h"

static HAL_StatusTypeDef e32_aux_wait(E32_Handle_t *e32)
{
    uint32_t start = HAL_GetTick();
    while (HAL_GPIO_ReadPin(e32->aux_port, e32->aux_pin) == GPIO_PIN_RESET) {
        if ((HAL_GetTick() - start) > E32_AUX_TIMEOUT_MS) {
            return HAL_TIMEOUT;
        }
    }
    // Datasheet says wait for 2ms after AUX returns to high
    HAL_Delay(2);
    return HAL_OK;
}

HAL_StatusTypeDef e32_change_mode(E32_Handle_t *e32, E32_Mode_t mode)
{    
    //  make sure the LoRA is free before changing pins
    if (e32_aux_wait(e32) != HAL_OK) return HAL_TIMEOUT;

    //  switch case for mode changing
    switch (mode)
    {
        case E32_MODE_0_NORMAL:
            HAL_GPIO_WritePin(e32->m0_port, e32->m0_pin, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(e32->m1_port, e32->m1_pin, GPIO_PIN_RESET);
            break;

        case E32_MODE_1_WAKEUP:
            HAL_GPIO_WritePin(e32->m0_port, e32->m0_pin, GPIO_PIN_SET);
            HAL_GPIO_WritePin(e32->m1_port, e32->m1_pin, GPIO_PIN_RESET);
            break;

        case E32_MODE_2_POWERSAVE:
            HAL_GPIO_WritePin(e32->m0_port, e32->m0_pin, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(e32->m1_port, e32->m1_pin, GPIO_PIN_SET);
            break;

        case E32_MODE_3_SLEEP:
            HAL_GPIO_WritePin(e32->m0_port, e32->m0_pin, GPIO_PIN_SET);
            HAL_GPIO_WritePin(e32->m1_port, e32->m1_pin, GPIO_PIN_SET);
            break;
    }
    HAL_Delay(10);

    //  make sure the LoRA is free after mode switch
    if (e32_aux_wait(e32) != HAL_OK) return HAL_TIMEOUT;

    e32->current_mode = mode;
    return HAL_OK;
}

HAL_StatusTypeDef e32_apply_config(E32_Handle_t *e32)
{    
    //  make config frame
    uint8_t config_frame[6];

    config_frame[0] = (uint8_t)E32_CMD_WRITE_SAVE;
    config_frame[1] = (uint8_t)((e32->config.address >> 8) & 0xFF); // Address high
    config_frame[2] = (uint8_t)(e32->config.address & 0xFF);        // Address low
    config_frame[3] = (uint8_t)((e32->config.parity     << 6) | 
                                (e32->config.uart_baud  << 3) | 
                                (e32->config.air_rate   << 0));
    config_frame[4] = (uint8_t)(e32->config.channel & 0x7F);        // Channel 0x00 - 0x45 (862-931MHz)
    config_frame[5] = (uint8_t)((e32->config.tx_mode                << 7) |
                                (e32->config.io_drive_mode          << 6) |
                                (e32->config.wireless_wakeup_time   << 3) |
                                (e32->config.fec_switch             << 2) |
                                (e32->config.tx_power               << 0));

    //  change mode to mode 3 (sleep)
    if (e32_change_mode(e32, E32_MODE_3_SLEEP) != HAL_OK) return HAL_ERROR;

    //  change baud rate to 9600 and parity to 8N1 formatting
    e32->uartHandle->Init.BaudRate = 9600;
    if (HAL_UART_Init(e32->uartHandle) != HAL_OK) return HAL_ERROR;
    
    //  send config frame
    if (HAL_UART_Transmit(e32->uartHandle, (uint8_t*)config_frame, 6, HAL_MAX_DELAY) != HAL_OK) return HAL_ERROR;
    if (e32_aux_wait(e32) != HAL_OK) return HAL_TIMEOUT;
    HAL_Delay(50);

    //  change mode to mode 0 (normal)
    if (e32_change_mode(e32, E32_MODE_0_NORMAL) != HAL_OK) return HAL_ERROR;

    //  Set baud rate to 115200 and parity 8N1 for normal operation
    e32->uartHandle->Init.BaudRate = 115200;
    if (HAL_UART_Init(e32->uartHandle) != HAL_OK) return HAL_ERROR;

    return HAL_OK;
}

HAL_StatusTypeDef e32_init(E32_Handle_t *e32)
{
    // Fixed transmission mode, address 0x0001, channel 0x06 (868MHz), Push-Pull drive
    e32->config = (E32_Config_t)
    {
        .address =                  0x0001,
        .air_rate =                 E32_AIR_2_4K,
        .uart_baud =                E32_BAUD_115200,
        .parity =                   E32_PARITY_8N1,
        .channel =                  E32_FREQ_CHANNEL_BYTE, // 0x06 (868MHz)
        .tx_power =                 E32_TX_20DBM,
        .fec_switch =               E32_FEC_ON,
        .wireless_wakeup_time =     E32_Wakeup_Time_250,
        .io_drive_mode =            E32_IO_Drive_Push_Pull,
        .tx_mode =                  E32_TX_FIXED // Fixed (addressed) transmission mode
    };

    return e32_apply_config(e32);
}

HAL_StatusTypeDef e32_send(E32_Handle_t *e32, const void *data, uint16_t size)
{
    if (e32_aux_wait(e32) != HAL_OK) return HAL_TIMEOUT;

    if (HAL_UART_Transmit(e32->uartHandle, (uint8_t*)data, size, HAL_MAX_DELAY) != HAL_OK) return HAL_ERROR;

    if (e32_aux_wait(e32) != HAL_OK) return HAL_TIMEOUT;

    return HAL_OK;
}

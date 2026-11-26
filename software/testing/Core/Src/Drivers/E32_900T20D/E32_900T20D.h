/**
 * @file E32_900T20D.h
 * @brief Driver for E32-900T20D LoRa module
 */

#ifndef E32_900T20D_H
#define E32_900T20D_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stm32f4xx_hal.h>
#include <stdint.h>

/* Forward declaration */
typedef struct Data_Packet Data_Packet_t;

/* Defines */
//  Head commands
#define E32_CMD_WRITE_SAVE      0xC0
#define E32_CMD_READ            0xC1
#define E32_CMD_WRITE_NOSAVE    0xC2
#define E32_CMD_VERSION         0xC3
#define E32_CMD_RESET           0xC4

#define E32_AUX_TIMEOUT_MS      1000

#define E32_FREQ_CHANNEL        868 //  868MHz
#define E32_FREQ_CHANNEL_BYTE   (E32_FREQ_CHANNEL - 862) // 0x06 (868MHz)

/* Enums */

typedef enum 
{
    E32_MODE_0_NORMAL       = 0, /*!< M0=0, M1=0 */
    E32_MODE_1_WAKEUP       = 1, /*!< M0=1, M1=0 */
    E32_MODE_2_POWERSAVE    = 2, /*!< M0=0, M1=1 */
    E32_MODE_3_SLEEP        = 3  /*!< M0=1, M1=1 (Config) */
} E32_Mode_t;

typedef enum 
{
    E32_AIR_0_3K    = 0,
    E32_AIR_1_2K    = 1,
    E32_AIR_2_4K    = 2,
    E32_AIR_4_8K    = 3,
    E32_AIR_9_6K    = 4,
    E32_AIR_19_2K   = 5
} E32_Air_Rate_t;

typedef enum 
{
    E32_BAUD_1200   = 0,
    E32_BAUD_2400   = 1,
    E32_BAUD_4800   = 2,
    E32_BAUD_9600   = 3,
    E32_BAUD_19200  = 4,
    E32_BAUD_38400  = 5,
    E32_BAUD_57600  = 6,
    E32_BAUD_115200 = 7
} E32_UART_Baud_t;

typedef enum 
{
    E32_PARITY_8N1  = 0,
    E32_PARITY_8O1  = 1,
    E32_PARITY_8E1  = 2
} E32_Parity_t;

typedef enum 
{
    E32_TX_20DBM    = 0,
    E32_TX_17DBM    = 1,
    E32_TX_14DBM    = 2,
    E32_TX_10DBM    = 3
} E32_TX_Power_t;

typedef enum 
{
    E32_FEC_OFF = 0,
    E32_FEC_ON  = 1 
} E32_FEC_Switch_t;

typedef enum 
{
    E32_Wakeup_Time_250     = 0,
    E32_Wakeup_Time_500     = 1,
    E32_Wakeup_Time_750     = 2,
    E32_Wakeup_Time_1000    = 3,
    E32_Wakeup_Time_1250    = 4,
    E32_Wakeup_Time_1500    = 5,
    E32_Wakeup_Time_1750    = 6,
    E32_Wakeup_Time_2000    = 7
} E32_Wireless_Wakeup_Time_t;

typedef enum
{
    E32_IO_Drive_Open_Collector = 0,
    E32_IO_Drive_Push_Pull      = 1
} E32_IO_Drive_Mode_t;

typedef enum 
{
    E32_TX_TRANSPARENT  = 0,
    E32_TX_FIXED        = 1
} E32_TX_Mode_t;

/* Structures */
typedef struct {
    uint16_t                    address;
    E32_Air_Rate_t              air_rate;
    E32_UART_Baud_t             uart_baud;
    E32_Parity_t                parity;
    uint8_t                     channel;
    E32_TX_Power_t              tx_power;
    E32_FEC_Switch_t            fec_switch;
    E32_Wireless_Wakeup_Time_t  wireless_wakeup_time;
    E32_IO_Drive_Mode_t         io_drive_mode;
    E32_TX_Mode_t               tx_mode;
} E32_Config_t;

typedef struct
{
    UART_HandleTypeDef  *uartHandle;
    GPIO_TypeDef        *m0_port;
    uint16_t            m0_pin;
    GPIO_TypeDef        *m1_port;
    uint16_t            m1_pin;
    GPIO_TypeDef        *aux_port;
    uint16_t            aux_pin;
    E32_Mode_t          current_mode;
    E32_Config_t        config;
} E32_Handle_t;

/* Public Functions */
HAL_StatusTypeDef e32_init(E32_Handle_t *e32);
HAL_StatusTypeDef e32_change_mode(E32_Handle_t *e32, E32_Mode_t mode);
HAL_StatusTypeDef e32_apply_config(E32_Handle_t *e32);
HAL_StatusTypeDef e32_send(E32_Handle_t *e32, const void *data, uint16_t size);

#ifdef __cplusplus
}
#endif

#endif /* E32_900T20D_H */

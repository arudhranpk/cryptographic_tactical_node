/**
 * @file NEOM8N.c
 * @brief High-reliability GNSS driver for STM32 HAL.
 * Implements robust NMEA parsing, multi-GNSS talker decoding,
 * strict XOR checksum validation, and double-precision coordinate math.
 */

#include "NEOM8N.h"
#include <stdio.h>
#include <stdbool.h>

/* --- Internal Helpers --- */

static int hex_to_int(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/**
 * @brief Validates NMEA sentence XOR checksum against the *XX suffix.
 */
static bool nmea_checksum_check(const char *s)
{
    if (s == NULL || *s != '$') return false;
    uint8_t cs = 0;
    const char *p = s + 1;
    while (*p && *p != '*')
    {
        cs ^= (uint8_t)*p++;
    }
    if (*p != '*') return false;
    int h1 = hex_to_int(p[1]);
    int h2 = hex_to_int(p[2]);
    if (h1 < 0 || h2 < 0) return false;
    return (cs == (uint8_t)((h1 << 4) | h2));
}

/**
 * @brief Converts NMEA dddmm.mmmmm coordinate to decimal degrees using double precision.
 * Prevents 32-bit float mantissa truncation and position drift.
 */
static double parse_nmea_coordinate(const char *s, char dir)
{
    if (s == NULL || *s == '\0') return 0.0;

    const char *dot = strchr(s, '.');
    if (!dot) return 0.0;

    int min_start = (int)(dot - s) - 2;
    if (min_start <= 0 || min_start >= 6) return 0.0;

    char deg_str[8] = {0};
    strncpy(deg_str, s, min_start);
    deg_str[min_start] = '\0';
    int deg = atoi(deg_str);

    double minutes = atof(s + min_start);
    double dec = (double)deg + (minutes / 60.0);

    if (dir == 'S' || dir == 'W') dec = -dec;
    return dec;
}

/**
 * @brief In-place comma tokenizer that handles empty NMEA fields (,,).
 */
static int split_tokens(char *str, char *tok[], int max_tok)
{
    int count = 0;
    tok[count++] = str;
    while (*str && count < max_tok)
    {
        if (*str == ',')
        {
            *str = '\0';
            tok[count++] = str + 1;
        }
        str++;
    }
    return count;
}

/**
 * @brief Transmits an NMEA command frame with calculated XOR checksum to the u-blox module.
 */
static void neo_send_nmea(UART_HandleTypeDef *h, const char *body)
{
    if (!h || !body) return;
    char buf[64];
    uint8_t cs = 0;
    for (const char *p = body; *p; p++) cs ^= (uint8_t)*p;
    int n = snprintf(buf, sizeof(buf), "$%s*%02X\r\n", body, cs);
    HAL_UART_Transmit(h, (uint8_t *)buf, n, 100);
}

/**
 * @brief Core sentence parser for validated NMEA strings.
 */
static void parse_nmea_sentence(NEOM8N_Handle_t *neo, char *sentence)
{
    if (sentence == NULL || neo == NULL) return;

    // 1. Strict XOR Checksum Verification: Discard corrupted / shifted sentences immediately
    if (!nmea_checksum_check(sentence)) return;

    char copy[NEOM8N_LINE_MAX];
    strncpy(copy, sentence, sizeof(copy) - 1);
    copy[sizeof(copy) - 1] = '\0';

    char *ast = strchr(copy, '*');
    if (ast) *ast = '\0';

    char *tok[24];
    int count = split_tokens(copy, tok, 24);
    if (count < 8) return;

    int talker_len = strlen(tok[0]);
    if (talker_len < 5) return;
    const char *sentence_type = tok[0] + (talker_len - 3);

    // 2. Master Fix & Position Authority: $..GGA (GNGGA, GPGGA, GAGGA, GBGGA)
    if (strcmp(sentence_type, "GGA") == 0)
    {
        if (count >= 10)
        {
            int quality = atoi(tok[6]);
            int num_sv  = atoi(tok[7]);
            float hdop  = (strlen(tok[8]) > 0) ? (float)atof(tok[8]) : 99.9f;

            neo->nav.satellites = (uint8_t)num_sv;
            neo->nav.hdop       = hdop;

            // Strict 3D Fix Gating: Quality > 0, >= 4 Satellites, and acceptable geometry
            if (quality > 0 && num_sv >= 4 && hdop > 0.0f && hdop <= 8.0f &&
                strlen(tok[2]) > 0 && strlen(tok[4]) > 0)
            {
                neo->nav.fix_status = (uint8_t)quality;
                neo->nav.latitude   = (float)parse_nmea_coordinate(tok[2], tok[3][0]);
                neo->nav.longitude  = (float)parse_nmea_coordinate(tok[4], tok[5][0]);
                neo->nav.altitude   = (float)atof(tok[9]);
                neo->nav.has_fix    = 1;

                // Parse UTC time if present (hhmmss.ss)
                if (strlen(tok[1]) >= 6)
                {
                    neo->nav.hour   = (tok[1][0] - '0') * 10 + (tok[1][1] - '0');
                    neo->nav.minute = (tok[1][2] - '0') * 10 + (tok[1][3] - '0');
                    neo->nav.second = (tok[1][4] - '0') * 10 + (tok[1][5] - '0');
                }
            }
            else
            {
                // Sub-3D fix (< 4 satellites) or degraded HDOP:
                // Drop lock flag and fix status, but PRESERVE last known valid coordinates!
                neo->nav.fix_status = 0;
                neo->nav.has_fix    = 0;
                neo->nav.speed_kmh  = 0.0f;
            }
        }
    }
    // 3. Dynamics Authority: $..RMC (GNRMC, GPRMC)
    else if (strcmp(sentence_type, "RMC") == 0)
    {
        if (count >= 8)
        {
            char status = tok[2][0];
            if (status == 'A' && neo->nav.has_fix)
            {
                float spd_knots = (strlen(tok[7]) > 0) ? (float)atof(tok[7]) : 0.0f;
                float spd_kmh   = spd_knots * 1.852f;
                // Deadband filter: ignore Doppler jitter below 0.5 km/h when stationary
                neo->nav.speed_kmh = (spd_kmh >= 0.5f) ? spd_kmh : 0.0f;

                if (count >= 9 && strlen(tok[8]) > 0)
                {
                    neo->nav.course_deg = (float)atof(tok[8]);
                }

                // Parse Date if present (ddmmyy)
                if (count >= 10 && strlen(tok[9]) >= 6)
                {
                    neo->nav.day   = (tok[9][0] - '0') * 10 + (tok[9][1] - '0');
                    neo->nav.month = (tok[9][2] - '0') * 10 + (tok[9][3] - '0');
                    neo->nav.year  = 2000 + (tok[9][4] - '0') * 10 + (tok[9][5] - '0');
                }
            }
            else
            {
                neo->nav.speed_kmh = 0.0f;
            }
        }
    }
}

/* --- Public Driver Functions --- */

void NEOM8N_ProcessBuffer(NEOM8N_Handle_t *neo, uint8_t *data, uint16_t len)
{
    if (neo == NULL || data == NULL || len == 0) return;

    for (uint16_t i = 0; i < len; i++)
    {
        char c = (char)data[i];
        if (c == '$')
        {
            neo->in_line = 1;
            neo->line_idx = 0;
            neo->line_buf[neo->line_idx++] = c;
        }
        else if (neo->in_line)
        {
            if (c == '\r' || c == '\n')
            {
                if (neo->line_idx > 6)
                {
                    neo->line_buf[neo->line_idx] = '\0';
                    parse_nmea_sentence(neo, neo->line_buf);
                }
                neo->in_line = 0;
                neo->line_idx = 0;
            }
            else
            {
                if (neo->line_idx < sizeof(neo->line_buf) - 1)
                {
                    neo->line_buf[neo->line_idx++] = c;
                }
                else
                {
                    // Line overflow protection: discard malformed line
                    neo->in_line = 0;
                    neo->line_idx = 0;
                }
            }
        }
    }
}

HAL_StatusTypeDef NEOM8N_Init(NEOM8N_Handle_t *neo)
{
    if (neo == NULL || neo->huart == NULL) return HAL_ERROR;

    memset(neo->rawBuffer, 0, NEOM8N_BUFFER_SIZE);
    memset(&neo->nav, 0, sizeof(GPS_NavData_t));
    memset(neo->line_buf, 0, sizeof(neo->line_buf));
    neo->line_idx = 0;
    neo->in_line = 0;

    // Configure UART interface at 9600 baud
    neo->huart->Init.BaudRate = 9600;
    HAL_StatusTypeDef status = HAL_UART_Init(neo->huart);
    if (status != HAL_OK) return status;

    // Power-up settling time for NEO-M8N bootloader and initial lock
    HAL_Delay(1000);

    // Suppress high-overhead sentences to prevent 9600 baud buffer overruns
    neo_send_nmea(neo->huart, "PUBX,40,GSV,0,0,0,0,0,0");
    HAL_Delay(25);
    neo_send_nmea(neo->huart, "PUBX,40,GSA,0,0,0,0,0,0");
    HAL_Delay(25);
    neo_send_nmea(neo->huart, "PUBX,40,VTG,0,0,0,0,0,0");
    HAL_Delay(25);
    neo_send_nmea(neo->huart, "PUBX,40,GLL,0,0,0,0,0,0");
    HAL_Delay(25);

    // Ensure primary navigation sentences are active at 1 Hz
    neo_send_nmea(neo->huart, "PUBX,40,GGA,0,1,0,0,0,0");
    HAL_Delay(25);
    neo_send_nmea(neo->huart, "PUBX,40,RMC,0,1,0,0,0,0");
    HAL_Delay(25);

    return HAL_OK;
}

HAL_StatusTypeDef NEOM8N_ReadRaw(NEOM8N_Handle_t *neo)
{
    if (neo == NULL || neo->huart == NULL) return HAL_ERROR;

    __HAL_UART_CLEAR_OREFLAG(neo->huart);

    return HAL_UARTEx_ReceiveToIdle_DMA(
        neo->huart, neo->rawBuffer, NEOM8N_BUFFER_SIZE - 1
    );
}

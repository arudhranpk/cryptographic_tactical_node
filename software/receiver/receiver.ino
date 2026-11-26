/**
 * @file receiver.ino
 * @brief ESP32 LoRa Ground Station: 1 Hz Real-Time Telemetry Decoder with Position Persistence.
 * Receives compact 19-byte telemetry frames over E32-900T20D LoRa (868 MHz, 2.4 kbps).
 * Maintains persistent coordinate filtering to prevent display jitter during satellite signal fluctuations.
 */

#include <Arduino.h>
#include "LoRa_E32.h"

// =============================================================================
// Pin Definitions (ESP32 Dev Module)
// =============================================================================
#define RX2_PIN       16   // ESP32 RX2 connects to E32 TX
#define TX2_PIN       17   // ESP32 TX2 connects to E32 RX
#define M0_PIN        33   // E32 M0 Mode Pin
#define M1_PIN        32   // E32 M1 Mode Pin
#define AUX_PIN       25   // E32 AUX Status Pin

// RF Operating Parameters (2.4 kbps Maximum Long-Range Air Rate)
#define LORA_CHANNEL   0x06                 // 868 MHz (Channel 0x06)
#define LORA_ADDRESS   0x0001               // Target/Module Address
#define LORA_AIR_RATE  AIR_DATA_RATE_010_24 // 2.4 kbps Air Data Rate

LoRa_E32 e32ttl(&Serial2, AUX_PIN, M0_PIN, M1_PIN);

// =============================================================================
// Compact Telemetry Packet Definition (Matches STM32 Telemetry_Payload_t)
// =============================================================================
typedef struct __attribute__((packed)) {
    uint16_t seq_num;       // Packet sequence counter
    uint8_t  fix_status;    // 0 = No Fix, 1 = 3D Fix, 2 = DGPS
    uint8_t  satellites;    // Number of satellites tracked
    float    latitude;      // Latitude in decimal degrees
    float    longitude;     // Longitude in decimal degrees
    float    altitude;      // Altitude in meters MSL
    uint16_t speed_0_1_kmh; // Speed in 0.1 km/h (e.g. 152 = 15.2 km/h)
    uint8_t  flags;         // Status flags (bit 0: fix valid)
} Telemetry_Payload_t;      // Exactly 19 bytes!

static_assert(sizeof(Telemetry_Payload_t) == 19, "Telemetry_Payload_t must be exactly 19 bytes");

// =============================================================================
// Reception Buffer & State
// =============================================================================
#define RX_BUFFER_MAX  256
static uint8_t  rxBuffer[RX_BUFFER_MAX];
static uint16_t rxBufferLen = 0;
static uint32_t lastByteTime = 0;
static uint32_t lastPacketTime = 0;
static uint32_t totalPackets = 0;

// Persistent Position Cache (prevents display flickering during momentary signal dips)
static float    s_lastLat = 0.0f;
static float    s_lastLon = 0.0f;
static float    s_lastAlt = 0.0f;
static bool     s_hasValidLock = false;

// =============================================================================
// Packet Decoder
// =============================================================================

void processTelemetryPayload(uint8_t* raw, uint16_t len, uint32_t interval) {
    totalPackets++;

    // 1. Strip 3-byte E32 fixed routing header if present [0x00, 0x01, 0x06]
    uint16_t offset = 0;
    if (len >= 3 && raw[0] == 0x00 && raw[1] == 0x01 && raw[2] == LORA_CHANNEL) {
        offset = 3;
    }

    uint8_t* payload = &raw[offset];
    uint16_t payloadLen = (len >= offset) ? (len - offset) : 0;

    // 2. Decode 19-byte compact telemetry struct
    if (payloadLen == sizeof(Telemetry_Payload_t)) {
        Telemetry_Payload_t* tel = (Telemetry_Payload_t*)payload;
        float speed = tel->speed_0_1_kmh / 10.0f;

        bool currentFix = (tel->flags & 0x01) && (tel->fix_status > 0);

        // Update persistent cache whenever valid non-zero coordinates arrive
        if (tel->latitude != 0.0f && tel->longitude != 0.0f) {
            s_lastLat = tel->latitude;
            s_lastLon = tel->longitude;
            s_lastAlt = tel->altitude;
            s_hasValidLock = true;
        }

        const char* fixStr = "No Fix (Searching...)";
        if (currentFix) {
            if (tel->fix_status == 1)      fixStr = "3D Autonomous Fix (1) [LOCK OK]";
            else if (tel->fix_status == 2) fixStr = "DGPS Differential Fix (2) [LOCK OK]";
            else if (tel->fix_status == 4) fixStr = "RTK Fixed (4) [PRECISION LOCK]";
            else if (tel->fix_status == 5) fixStr = "RTK Float (5) [LOCK OK]";
        } else if (s_hasValidLock) {
            fixStr = "No Fix (Searching...) [HOLDING LAST KNOWN]";
        }

        Serial.println("\n============================================================");
        Serial.printf(" [LoRa Telemetry #%u | Packet Seq #%u | Interval: %u ms]\n",
                      totalPackets, tel->seq_num, interval);
        Serial.printf("  * Fix Status : %s\n", fixStr);
        Serial.printf("  * Satellites : %u Tracked\n", tel->satellites);

        if (currentFix) {
            char latDir = (s_lastLat >= 0.0f) ? 'N' : 'S';
            char lonDir = (s_lastLon >= 0.0f) ? 'E' : 'W';
            Serial.printf("  * Position   : Lat: %.6f° %c | Lon: %.6f° %c\n",
                          fabs(s_lastLat), latDir, fabs(s_lastLon), lonDir);
            Serial.printf("  * Altitude   : %.1f m (MSL)\n", s_lastAlt);
            Serial.printf("  * Speed      : %.1f km/h (%.1f knots)\n", speed, speed / 1.852f);
        } else if (s_hasValidLock) {
            char latDir = (s_lastLat >= 0.0f) ? 'N' : 'S';
            char lonDir = (s_lastLon >= 0.0f) ? 'E' : 'W';
            Serial.printf("  * Position   : Lat: %.6f° %c | Lon: %.6f° %c [HOLD]\n",
                          fabs(s_lastLat), latDir, fabs(s_lastLon), lonDir);
            Serial.printf("  * Altitude   : %.1f m (MSL)\n", s_lastAlt);
            Serial.println("  * Speed      : --");
        } else {
            Serial.println("  * Position   : [Searching for GPS Satellites...]");
            Serial.println("  * Altitude   : --");
            Serial.println("  * Speed      : --");
        }
        Serial.println("============================================================");
    }
    // Fallback: If raw text / other bytes arrive
    else {
        Serial.printf("\n[LoRa Raw Packet #%u | %u bytes | Interval: %u ms]\n",
                      totalPackets, payloadLen, interval);
        Serial.print("  HEX: ");
        for (uint16_t i = 0; i < payloadLen; i++) {
            if (payload[i] < 0x10) Serial.print("0");
            Serial.print(payload[i], HEX);
            Serial.print(" ");
        }
        Serial.println();
    }
}

// =============================================================================
// E32 LoRa Configuration (2.4 kbps Long Range, 868MHz, Addr 0x0001, UART 115200)
// =============================================================================

void configureLoRaModule() {
    ResponseStructContainer c = e32ttl.getConfiguration();
    if (c.status.code != SUCCESS) {
        delay(200);
        c = e32ttl.getConfiguration();
    }

    if (c.status.code == SUCCESS) {
        Configuration cfg = *(Configuration*) c.data;
        bool needUpdate = false;

        if (cfg.SPED.airDataRate != LORA_AIR_RATE) {
            cfg.SPED.airDataRate = LORA_AIR_RATE; // 2.4 kbps
            needUpdate = true;
        }
        if (cfg.CHAN != LORA_CHANNEL) {
            cfg.CHAN = LORA_CHANNEL; // 0x06 (868 MHz)
            needUpdate = true;
        }
        if (cfg.SPED.uartBaudRate != UART_BPS_115200) {
            cfg.SPED.uartBaudRate = UART_BPS_115200; // 115200 baud
            needUpdate = true;
        }
        if (cfg.OPTION.fec != FEC_1_ON) {
            cfg.OPTION.fec = FEC_1_ON;
            needUpdate = true;
        }
        uint16_t curAddr = ((uint16_t)cfg.ADDH << 8) | cfg.ADDL;
        if (curAddr != LORA_ADDRESS) {
            cfg.ADDH = (uint8_t)(LORA_ADDRESS >> 8);
            cfg.ADDL = (uint8_t)(LORA_ADDRESS & 0xFF);
            needUpdate = true;
        }
        if (cfg.OPTION.fixedTransmission != FT_FIXED_TRANSMISSION) {
            cfg.OPTION.fixedTransmission = FT_FIXED_TRANSMISSION;
            needUpdate = true;
        }

        if (needUpdate) {
            Serial.println("[E32 Config]: Saving Settings (868MHz, 2.4kbps AIR RATE, Addr 0x0001, UART 115200)...");
            ResponseStatus rs = e32ttl.setConfiguration(cfg, WRITE_CFG_PWR_DWN_SAVE);
            if (rs.code == SUCCESS) {
                Serial.println("[E32 Config]: 2.4 kbps Long Range Saved to EEPROM Successfully!");
            }
        } else {
            Serial.println("[E32 Config]: Module already configured for 2.4 kbps.");
        }
        c.close();
    }

    e32ttl.setMode(MODE_0_NORMAL);
}

// =============================================================================
// Setup & Loop
// =============================================================================

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 1000);
    delay(200);

    Serial.println("\n============================================================");
    Serial.println("  E32-900T20D LoRa Ground Station (1 Hz Real-Time Telemetry)");
    Serial.println("  Air Rate: 2.4 kbps (Long Range) | Payload: 19B Compact Packet");
    Serial.printf ("  Pins: RX=%d, TX=%d | M0=%d, M1=%d, AUX=%d\n", RX2_PIN, TX2_PIN, M0_PIN, M1_PIN, AUX_PIN);
    Serial.println("============================================================");

    Serial2.begin(9600, SERIAL_8N1, RX2_PIN, TX2_PIN);
    e32ttl.begin();
    configureLoRaModule();

    Serial2.begin(115200, SERIAL_8N1, RX2_PIN, TX2_PIN);

    delay(100);
    while (Serial2.available() > 0) Serial2.read();
    rxBufferLen = 0;

    Serial.println("Listening on 868 MHz (Channel 0x06) at 2.4 kbps... Ready!\n");
}

void loop() {
    while (Serial2.available() > 0) {
        if (rxBufferLen < RX_BUFFER_MAX - 1) {
            rxBuffer[rxBufferLen++] = (uint8_t)Serial2.read();
            lastByteTime = millis();
        } else {
            Serial2.read();
        }
    }

    if (rxBufferLen > 0 && (millis() - lastByteTime >= 25)) {
        uint32_t now = millis();
        uint32_t interval = (lastPacketTime > 0) ? (now - lastPacketTime) : 0;
        lastPacketTime = now;

        processTelemetryPayload(rxBuffer, rxBufferLen, interval);

        rxBufferLen = 0;
    }
}

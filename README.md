# Cryptographic Tactical Node

## Overview
The **Cryptographic Tactical Node** is an ultra-secure, field-deployable GPS asset tracker and tactical telemetry unit. It acquires high-precision geolocation coordinates via GPS, encrypts the payload using an onboard hardware secure element, and broadcasts encrypted tactical packets over long distances using a high-power LoRA transceiver. The node also incorporates physical anti-tamper detection circuitry to safeguard cryptographic keys against physical extraction.

## Features
- **High-Precision Positioning**: Uses a u-blox NEO-M8N GPS module for accurate geolocation telemetry.
- **Hardware-Backed Cryptography**: Integrates an NXP SE050 Secure Element (Common Criteria EAL 6+) for robust payload encryption (ECC-256) and hardware key storage.
- **Long-Range Tactical Telemetry**: Features an Ebyte E32-900T20D LoRA Radio capable of +20 dBm RF output power for encrypted long-distance broadcasts.
- **Anti-Tampering System**: Includes a physical tactile intrusion switch with an RC filter that triggers immediate internal key wipes on the MCU upon tampering.
- **Robust Power Architecture**: Powered by a 2S 18650 Li-Ion battery pack with resettable fuse, P-MOSFET reverse polarity protection, and overcurrent protection. Includes a synchronous buck converter (TPS563201) to a 5V rail and dual isolated 3.3V LDOs to mitigate cryptographic side-channel noise.
- **Direct USB Bypass Power**: Ability to power the device directly via a USB-C sink for bench and field operation without batteries.
- **Smart Power Management**: Operates primarily in sleep mode (~289 µA) and bursts active operations (5% duty cycle), achieving up to 8 days of continuous tactical runtime on a 2600mAh battery.

## Core Subsystems & Pin Mappings

### 1. MCU & Logic
- **Microcontroller**: STM32F411CEUx (ARM Cortex-M4F, 100 MHz, 512 KB Flash, 128 KB SRAM).
- **Status Indicators**: Addressable RGB WS2812B-2020 LED (DMA timed on `PB1 / TIM3_CH4`) and dual white status LEDs (`PA1 / STATUS_LED_0` to D5, `PA0 / STATUS_LED_1` to D6).
- **Telemetry**: Battery voltage monitoring via a 33kΩ/5.1kΩ voltage divider mapped to `PA6 (ADC1_IN6)`.

### 2. Cryptographic Security Domain
- **Isolated Power Domain**: Complete power isolation of the NXP SE050 via a dedicated `+CRYPT_3V3` LDO regulator, mitigating Differential/Correlation Power Analysis (DPA/CPA) attacks.
- **Root of Trust**: All cryptographic root keys, certificates, and asymmetric credentials reside inside the SE050.
- **Bus Integrity**: I2C pull-up resistors (R18, R19) are located directly on the `+CRYPT_3V3` domain to isolate switching noise. Mapped to `PB8 (I2C1_SCL)` and `PB9 (I2C1_SDA)`.

### 3. Power Supply
- **Battery**: 2x 18650 in series (7.4V nominal).
- **Protection**: Resettable PPTC Fuse (3.7A trip) + P-MOSFET (FDN304PZ) reverse polarity protection with Zener gate clamp (1SMA4734A).
- **Power Switch**: Direct SPDT slide switch (SS-12D10L7-XKB) guaranteeing 0.0 µA standby shelf bleed when OFF.

## Repository Structure & Deep Dive

### `hardware/` Directory
Contains the complete KiCad schematic capture, PCB layout, and physical design files. Optimized for a 2-layer FR4 bare PCB fabrication (LionCircuits MII) and manual hand-assembly.
- **KiCad Project (`kicad/`)**: Built utilizing a hierarchical multi-sheet approach:
  - `Power.kicad_sch`: Defines the 2S battery input, reverse protection, TPS563201 buck converter, and dual TLV74333 LDOs.
  - `STM32.kicad_sch`: Defines the STM32F411 MCU, crystals (25MHz HSE, 32.768kHz LSE), boot/reset circuitry, and WS2812B.
  - `LoRA.kicad_sch`: Ebyte E32-900T20D UART integration (TX/RX mapped to `PA2`/`PA3`), and Mode/AUX controls.
  - `GPS.kicad_sch`: NEO-M8N GPS UART integration (TX/RX mapped to `PA9`/`PA10`). 
  - `Crypt.kicad_sch`: NXP SE050 integration with localized I2C pull-ups.
  - `Tampering.kicad_sch`: Intrusion switch (S3) routed to `PC13 / RTC_TAMP1` via an RC filter to block RF rectification.
- **Custom Libraries (`custom/`)**: Features manually verified symbols and footprints for the Ebyte LoRA module, SE050, TS-series switches, and NEO-M8N breakout.
- **3D CAD (`cad_files/`)**: STEP files (`.step`, `.IGS`) for the switches, WS2812B, GPS, and fuse components to ensure accurate physical 3D modeling and enclosure clearances.
- **Datasheets (`datasheet/`)**: A complete offline repository of every critical component datasheet (STM32F411, TPS563201, E32-900T20D, SE050, NEO-M8N, WS2812B, etc.).
- **Exports**: Contains a comprehensive Bill of Materials (`BOM.xlsx`) and viewable PDF exports of the schematic and PCB (`viewable/`).

### `software/` Directory
Contains the firmware source code for the STM32 microcontroller. The initial prototype (`software/testing/`) is generated via STM32CubeIDE relying on the STM32 HAL library.
- **Core Logic (`Core/Src/main.c`)**: 
  - Overrides the `_write` function to route `printf` debug streams via UART2 at 115200 baud to the PC.
  - Features an asynchronous, non-blocking polling architecture to read raw UART1 bytes (0ms timeout) from the GPS module.
  - Implements a robust `parse_nmea` parser that intercepts `$GNGGA` and `$GPGGA` sentences, manually tokenizes CSV fields, and extracts latitude, longitude, altitude, time, satellite count, and HDOP into global state variables.
  - Clears `UART_FLAG_ORE` (Overrun Errors) gracefully to prevent HAL jamming.
- **Addressable RGB Driver (`Core/Src/Drivers/WS2812/`)**:
  - Implements a non-blocking DMA-driven PWM transmission utilizing Timer 3 (`TIM3_CH4`).
  - Pre-allocates a buffer (`pwmData`) combining 24-bits of GRB color data and 250 zero-bits to enforce the strict >50μs WS2812 reset latch time.
  - Leverages the `HAL_TIM_PWM_PulseFinishedCallback` to seamlessly halt the DMA transfer and reset the busy state (`isSending`) upon completion.

### `notes/` Directory
An Obsidian vault containing engineering notes, calculations, and hardware research.
- **`DESIGN_DECISIONS.md`**: Found in the root, this is the ground-truth design authority. It meticulously logs the rationale behind intentional architectural quirks, such as swapping UART1/UART2 pinmuxes for uncrossed 2-layer routing, directly driving the WS2812 from a 3.3V logic level without a shifter, and excluding a coin cell battery (since keys reside in the SE050).
- **`Calculation.md`**: Documents the math driving the tactical duty cycle (1s active, 19s sleep) resulting in an average current of 10.08 mA and proving the ~8 day runtime.
- **`Components.md` / `Circuits.md`**: Aggregates links, reference topologies (e.g., P-MOSFET reverse protection), and supplier URLs (Robu, Sharvi, LionCircuits).

### Root Scripts
- `update.sh`: A one-line utility to `git pull origin main`.
- `upload.sh`: A streamlined script that automatically prompts for a commit message and pushes changes back to `main`.

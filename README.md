# Voice-Controlled AI Assistant (STM32 + ESP32)

A voice assistant built from an **STM32F103C8T6 (Blue Pill)** and an **ESP32 NodeMCU**. Press a button, ask a question, and hear a short spoken answer. The OLED and LEDs show what the system is doing at every step.

Course: Embedded System Architecture, BS Embedded Systems, The University of Lahore
Team: Muhammad Ali Abid (70175812), Muhammad Zaim Abid (70175807), Salman Ali (70175770)
Supervisor: Dr. Muhammad Irfan

## How it works

```
Button -> STM32 --UART--> ESP32 -> Wit.ai (speech to text)
                            |-----> IGRIS API -> Gemini (answer, max 15 words)
                            |-----> Wit.ai (text to speech) -> amplifier -> speaker
STM32 <--UART-- status messages; OLED + LEDs show the state
```

1. Button press (interrupt) makes the STM32 send `START`.
2. The ESP32 records 3 s of audio (8 kHz, 16-bit mono) from the INMP441 microphone.
3. Wit.ai converts the audio to text.
4. The text goes to the IGRIS API, which asks Gemini for an answer of 15 words or fewer, using stored conversation memory.
5. Wit.ai converts the answer to speech and the ESP32 plays it through the MAX98357A amplifier.

## Repository layout

| Folder / file | Contents |
|---|---|
| `stm32_firmware/` | STM32CubeIDE (HAL) code: `app.c`, `app.h`, custom SSD1306 driver `oled.c`, `oled.h`, `font8x16.h` |
| `esp32_firmware/` | Arduino sketch `esp32_firmware.ino` |
| `igris-api/` | Flask API for Vercel: `index.py`, `requirements.txt`, `.env.example` |
| `docs/` | Project report and photos |

## Hardware

- STM32F103C8T6 Blue Pill, ESP32 NodeMCU
- INMP441 I2S microphone, MAX98357A I2S amplifier, 3 W speaker
- SSD1306 0.96" I2C OLED, push button, red / green / blue / yellow LEDs, one 220 ohm resistor
- Power: 2 x 18650 cells in series, slide switch, buck converter set to 5 V, 3.3 V regulator (TO-220), capacitors

### Power

Battery (about 7.4 V) -> switch -> buck converter (5 V) -> ESP32 VIN and MAX98357A VIN. The 5 V rail also feeds a 3.3 V regulator that powers the Blue Pill 3.3 V pin and the OLED. The microphone runs from the ESP32 3V3 pin. All grounds are common.

### STM32 wiring

| Pin | Connected to |
|---|---|
| PA0 | Push button to GND (falling-edge interrupt, internal pull-up) |
| PA9 / PA10 | ESP32 GPIO16 (RX) / GPIO17 (TX), crossed |
| PB6 / PB7 | OLED SCL / SDA |
| PB12 / PB13 / PB14 / PB15 | Red / green / blue / yellow LED anodes |

LED cathodes are joined and go to GND through one shared 220 ohm resistor (only one LED is on at a time).

### ESP32 wiring

| Pin | Connected to |
|---|---|
| GPIO26 / GPIO25 / GPIO33 | INMP441 SCK / WS / SD (L/R to GND) |
| GPIO27 / GPIO14 / GPIO32 | MAX98357A BCLK / LRC / DIN |
| GPIO16 / GPIO17 | STM32 PA9 / PA10 (UART2 RX / TX) |

## UART protocol

115200 baud, 8N1, newline-terminated ASCII.

| Message | Direction | Meaning |
|---|---|---|
| `START` | STM32 to ESP32 | Begin a request |
| `RECORD_DONE` | ESP32 to STM32 | Recording finished |
| `THINKING` | ESP32 to STM32 | Question sent to the AI |
| `REPLY_READY` | ESP32 to STM32 | Answer ready, playback starting |
| `DONE` | ESP32 to STM32 | Playback finished |
| `ERROR[:reason]` | ESP32 to STM32 | Failure (WiFi lost, No speech heard, Speech API failed, AI API failed, Voice API failed) |

## STM32 states

| State | LED | OLED |
|---|---|---|
| Idle | Blue blinking | Ready |
| Listening | Green | 3-2-1 countdown |
| Processing | Yellow blinking | Processing |
| Thinking | Yellow | Thinking |
| Speaking | Green | Speaking |
| Error | Red (3 s) | Reason text, then back to Idle |

A 60 s timeout moves the system to Error if the ESP32 stops responding.

## Setup

### 1. IGRIS API (Vercel)

1. Copy `.env.example` to `.env` for local use and fill in the values below.
2. Run locally: `pip install -r requirements.txt` then `python index.py`.
3. Deploy to Vercel and add the same values as environment variables.

| Variable | Purpose |
|---|---|
| `GEMINI_API_KEY` | Your Google Gemini key (stays on the server) |
| `IGRIS_API_KEY` | Key the ESP32 must send in the `X-API-Key` header (choose your own) |
| `REDIS_URL` | Redis database for conversation memory |
| `GEMINI_MODEL` | Optional model name |
| `MAX_WORDS`, `MEMORY_TURNS`, `MEMORY_TTL` | Optional: reply limit (15), remembered exchanges (6), memory lifetime (1 h) |

Endpoints: `/` status, `/chat?q=...` question, `/reset` clear memory.

### 2. ESP32

1. Install the ESP32 board package and the Arduino IDE.
2. Open `esp32_firmware/esp32_firmware.ino` and fill in your Wi-Fi name and password, your Wit.ai token, your IGRIS API URL and `IGRIS_API_KEY`.
3. Upload. Typing `t` in the Serial Monitor triggers a test request without the STM32.

### 3. STM32

1. In STM32CubeIDE create a Blue Pill project: HSE 8 MHz, PLL x9 for 72 MHz, USART1 (115200), I2C1, PA0 as EXTI, PB12 to PB15 as outputs.
2. Add the files from `stm32_firmware/` and call the app functions from `main.c`.
3. Build and flash.

## Security

Never commit real Wi-Fi passwords or API keys. Keep them in `.env` (already in `.gitignore`) or Vercel environment variables, and use placeholders in the firmware you publish.

## Notes

- The prototype was built on vero board. A PCB was designed in EasyEDA but not fabricated.
- The recording uses 8 kHz audio so the ESP32 has enough free memory for TLS connections.
- Playback reads the sample rate from the WAV header so the voice has the correct speed.

## Limitations and future work

Needs internet; fixed 3 s recording; 15-word answers; possible improvements are voice activity detection, a wake word, a charging circuit, an enclosure and the fabricated PCB.

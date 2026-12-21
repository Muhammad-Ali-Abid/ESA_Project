# Voice-Controlled AI Assistant (STM32 + ESP32)

## Files
- esp32_firmware/esp32_firmware.ino : ESP32 voice + AI node (Arduino IDE)
- stm32_firmware/app.c, app.h       : STM32 UI module (STM32CubeIDE, HAL)

## Wiring
| Signal            | STM32 Blue Pill | ESP32 NodeMCU | Other |
|-------------------|-----------------|---------------|-------|
| UART STM32 -> ESP | PA9  (USART1 TX) | GPIO16 (RX2) |       |
| UART ESP -> STM32 | PA10 (USART1 RX) | GPIO17 (TX2) |       |
| Ground            | GND             | GND           | common ground required |
| Push button       | PA0 -> GND      |               | internal pull-up |
| OLED SSD1306      | PB6 SCL, PB7 SDA, 3.3V, GND | |       |
| LEDs (220 ohm each) | PB12 Red, PB13 Green, PB14 Blue, PB15 Yellow | | LED anode to pin via resistor, cathode to GND |
| INMP441 mic       |                 | SCK 26, WS 25, SD 33 | VDD 3.3V, GND, L/R to GND |
| MAX98357A amp     |                 | BCLK 27, LRC 14, DIN 32 | VIN 5V, GND, speaker on +/- |

## STM32CubeMX settings
- Clock: 8 MHz HSE, 72 MHz SYSCLK
- USART1: Asynchronous, 115200 8N1, NVIC "USART1 global interrupt" enabled
- I2C1: Standard/Fast mode (PB6/PB7)
- PA0: GPIO_EXTI0, "External Interrupt Mode with Falling edge", Pull-up, NVIC "EXTI line0" enabled
- PB12..PB15: GPIO_Output
- Add the stm32-ssd1306 library (ssd1306.c/.h, ssd1306_fonts.c/.h, ssd1306_conf.h);
  in ssd1306_conf.h set SSD1306_USE_I2C, I2C port hi2c1, address 0x78, 128x64, enable Font_7x10, Font_11x18, Font_16x26
- Copy app.c / app.h into Core/Src and Core/Inc
- In main.c: #include "app.h", call app_init() before the while loop, and app_loop() inside it

## UART protocol (115200 8N1, each message ends with \n)
| Direction | Message | Meaning |
|-----------|---------|---------|
| STM32 -> ESP32 | START | button pressed, start recording |
| ESP32 -> STM32 | RECORD_DONE | 3 s recording finished |
| ESP32 -> STM32 | THINKING | text sent to the AI API |
| ESP32 -> STM32 | REPLY_READY | speech ready, playback starts |
| ESP32 -> STM32 | DONE | playback finished, back to idle |
| ESP32 -> STM32 | ERROR or ERROR:reason | failure (WiFi lost, API failed, no speech heard...) |

## State table
| State | OLED | LED |
|-------|------|-----|
| Idle | Ready, press the button | Blue blinking |
| Listening | Listening... 3, 2, 1 | Green |
| Processing | Processing... | Yellow blinking |
| Thinking | Thinking... | Yellow |
| Speaking | Speaking... | Green |
| Error | Error + reason | Red (3 s, then Idle) |

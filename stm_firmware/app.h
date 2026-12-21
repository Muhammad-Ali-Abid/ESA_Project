/*
  Voice assistant - STM32F103C8T6 (Blue Pill) user-interface module.

  Handles: push-button interrupt, UART link to the ESP32, SSD1306 OLED (I2C),
  4 status LEDs and the state machine.

  Use from the CubeMX-generated main.c:
      #include "app.h"
      ...
      app_init();            // after MX_xxx_Init() calls
      while (1) { app_loop(); }
*/
#ifndef APP_H
#define APP_H

#include "main.h"

void app_init(void);
void app_loop(void);

#endif

/*
  Minimal SSD1306 128x64 I2C OLED driver (no external library).
  Uses I2C1 (hi2c1). Text is drawn from a built-in 8x16 font and can be scaled up.
*/
#ifndef OLED_H
#define OLED_H

#include "main.h"

#define OLED_WIDTH   128
#define OLED_HEIGHT  64

void oled_init(void);
void oled_clear(void);                                   /* clears the RAM buffer only */
void oled_update(void);                                  /* sends the buffer to the screen */
void oled_print(int x, int y, const char *s, int scale); /* scale 1 = 8x16 px per char */
void oled_print_center(int y, const char *s, int max_scale); /* centred, scale shrinks to fit */

#endif

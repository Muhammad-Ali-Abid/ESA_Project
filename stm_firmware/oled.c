#include "oled.h"
#include <string.h>
#include "font8x16.h"

extern I2C_HandleTypeDef hi2c1;

#define OLED_ADDR      (0x3C << 1)    /* change to (0x3D << 1) if your module uses 0x3D */
#define CTRL_COMMAND   0x00
#define CTRL_DATA      0x40
#define I2C_TIMEOUT    100

static uint8_t fb[OLED_WIDTH * OLED_HEIGHT / 8];   /* frame buffer: 8 pages x 128 columns */

static void oled_cmd(uint8_t c) {
    HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR, CTRL_COMMAND, I2C_MEMADD_SIZE_8BIT, &c, 1, I2C_TIMEOUT);
}

void oled_init(void) {
    HAL_Delay(100);                    /* let the display power up */
    static const uint8_t init[] = {
        0xAE,             /* display off */
        0xD5, 0x80,       /* clock divide / oscillator */
        0xA8, 0x3F,       /* multiplex ratio: 64 rows */
        0xD3, 0x00,       /* display offset */
        0x40,             /* start line 0 */
        0x8D, 0x14,       /* charge pump on */
        0x20, 0x00,       /* horizontal addressing mode */
        0xA1,             /* segment remap (flip horizontally) */
        0xC8,             /* COM scan direction (flip vertically) */
        0xDA, 0x12,       /* COM pins configuration */
        0x81, 0xCF,       /* contrast */
        0xD9, 0xF1,       /* pre-charge period */
        0xDB, 0x40,       /* VCOMH level */
        0xA4,             /* follow RAM content */
        0xA6,             /* normal (not inverted) */
        0xAF              /* display on */
    };
    for (uint32_t i = 0; i < sizeof(init); i++) oled_cmd(init[i]);
    oled_clear();
    oled_update();
}

void oled_clear(void) {
    memset(fb, 0, sizeof(fb));
}

void oled_update(void) {
    oled_cmd(0x21); oled_cmd(0); oled_cmd(127);   /* column range 0..127 */
    oled_cmd(0x22); oled_cmd(0); oled_cmd(7);     /* page range 0..7 */
    HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR, CTRL_DATA, I2C_MEMADD_SIZE_8BIT,
                      fb, sizeof(fb), 1000);
}

static void set_pixel(int x, int y) {
    if (x < 0 || x >= OLED_WIDTH || y < 0 || y >= OLED_HEIGHT) return;
    fb[(y >> 3) * OLED_WIDTH + x] |= (uint8_t)(1u << (y & 7));
}

static void draw_char(int x, int y, char c, int scale) {
    if (c < 32 || c > 126) c = '?';
    const uint8_t *g = font8x16[c - 32];
    for (int col = 0; col < 8; col++) {
        for (int row = 0; row < 16; row++) {
            if ((g[(row >> 3) * 8 + col] >> (row & 7)) & 1) {
                for (int dx = 0; dx < scale; dx++)
                    for (int dy = 0; dy < scale; dy++)
                        set_pixel(x + col * scale + dx, y + row * scale + dy);
            }
        }
    }
}

void oled_print(int x, int y, const char *s, int scale) {
    while (*s) {
        draw_char(x, y, *s++, scale);
        x += 8 * scale;
    }
}

void oled_print_center(int y, const char *s, int max_scale) {
    int len = (int)strlen(s);
    int scale = max_scale;
    while (scale > 1 && len * 8 * scale > OLED_WIDTH) scale--;
    int x = (OLED_WIDTH - len * 8 * scale) / 2;
    if (x < 0) x = 0;
    oled_print(x, y, s, scale);
}

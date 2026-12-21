/*
  Voice assistant - STM32 state machine.

  UART protocol (115200 8N1, messages end with '\n'):
      STM32 -> ESP32 : START
      ESP32 -> STM32 : RECORD_DONE, THINKING, REPLY_READY, DONE, ERROR[:reason]

  CubeMX settings this file expects (names are the CubeMX defaults):
      USART1  : Asynchronous, 115200, 8N1, global interrupt ENABLED   (PA9 TX, PA10 RX)
      I2C1    : 100/400 kHz                                           (PB6 SCL, PB7 SDA)
      PA0     : GPIO_EXTI0, falling edge, internal pull-up, EXTI0 interrupt ENABLED
      PB12..15: GPIO_Output (Red, Green, Blue, Yellow LED through 220 ohm)
  OLED driver: own minimal driver (oled.c / oled.h / font8x16.h) on I2C1.
*/

#include "app.h"
#include "oled.h"
#include <string.h>
#include <stdio.h>

extern UART_HandleTypeDef huart1;

/* ---------------- Pin map ---------------- */
#define BTN_PIN         GPIO_PIN_0            /* PA0, to GND when pressed */
#define LED_PORT        GPIOB
#define LED_RED_PIN     GPIO_PIN_12
#define LED_GREEN_PIN   GPIO_PIN_13
#define LED_BLUE_PIN    GPIO_PIN_14
#define LED_YELLOW_PIN  GPIO_PIN_15

/* ---------------- Timing (ms) ---------------- */
#define DEBOUNCE_MS      200
#define LISTEN_MS        3000      /* matches the 3 s recording on the ESP32 */
#define BLINK_IDLE_MS    500
#define BLINK_PROC_MS    250
#define ERROR_SHOW_MS    3000
#define REQUEST_TIMEOUT  60000     /* whole request, from START to DONE */

typedef enum { ST_IDLE, ST_LISTENING, ST_PROCESSING, ST_THINKING, ST_SPEAKING, ST_ERROR } State;

static State state = ST_IDLE;
static uint32_t stateStart = 0;
static uint32_t requestStart = 0;

/* ---- button (set in interrupt) ---- */
static volatile uint8_t  btnPressed = 0;
static volatile uint32_t lastBtnTick = 0;

/* ---- UART receive (one byte at a time, interrupt driven) ---- */
static uint8_t rxByte;
static char    rxBuf[40];
static uint8_t rxLen = 0;
static volatile uint8_t cmdReady = 0;
static char    cmdBuf[40];

/* ---- display bookkeeping ---- */
static int  shownDigit = -1;
static char errText[17] = "";

/* ================= LEDs ================= */
static void leds_off(void) {
    HAL_GPIO_WritePin(LED_PORT, LED_RED_PIN | LED_GREEN_PIN | LED_BLUE_PIN | LED_YELLOW_PIN, GPIO_PIN_RESET);
}

static void led_set(uint16_t pin, uint8_t on) {
    HAL_GPIO_WritePin(LED_PORT, pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/* ================= OLED ================= */
static void oled_text(const char *line1, const char *line2) {
    oled_clear();
    oled_print_center(8, line1, 2);                    /* big title */
    if (line2) oled_print_center(48, line2, 1);        /* small second line */
    oled_update();
}

static void oled_countdown(int digit) {
    char s[2] = { (char)('0' + digit), 0 };
    oled_clear();
    oled_print_center(0, "Listening...", 1);
    oled_print_center(16, s, 3);                       /* large 3, 2, 1 */
    oled_update();
}

/* ================= State machine ================= */
static void enter_state(State s) {
    state = s;
    stateStart = HAL_GetTick();
    shownDigit = -1;
    leds_off();

    switch (s) {
    case ST_IDLE:
        oled_text("Ready", "Press the button");
        break;                                           /* blue blinks in app_loop */
    case ST_LISTENING:
        led_set(LED_GREEN_PIN, 1);
        oled_countdown(3);
        shownDigit = 3;
        break;
    case ST_PROCESSING:
        oled_text("Processing", "...");                  /* yellow blinks in app_loop */
        break;
    case ST_THINKING:
        led_set(LED_YELLOW_PIN, 1);
        oled_text("Thinking", "...");
        break;
    case ST_SPEAKING:
        led_set(LED_GREEN_PIN, 1);
        oled_text("Speaking", "...");
        break;
    case ST_ERROR:
        led_set(LED_RED_PIN, 1);
        oled_text("Error", errText);
        break;
    }
}

static void show_error(const char *reason) {
    strncpy(errText, reason, sizeof(errText) - 1);
    errText[sizeof(errText) - 1] = 0;
    enter_state(ST_ERROR);
}

static void send_start(void) {
    const char msg[] = "START\n";
    HAL_UART_Transmit(&huart1, (uint8_t *)msg, sizeof(msg) - 1, 100);
}

static void handle_command(const char *cmd) {
    if (strcmp(cmd, "RECORD_DONE") == 0 && state == ST_LISTENING) {
        enter_state(ST_PROCESSING);
    } else if (strcmp(cmd, "RECORD_DONE") == 0 && state == ST_PROCESSING) {
        /* already there */
    } else if (strcmp(cmd, "THINKING") == 0 &&
               (state == ST_LISTENING || state == ST_PROCESSING)) {
        enter_state(ST_THINKING);
    } else if (strcmp(cmd, "REPLY_READY") == 0 && state != ST_IDLE && state != ST_ERROR) {
        enter_state(ST_SPEAKING);
    } else if (strcmp(cmd, "DONE") == 0 && state != ST_IDLE) {
        enter_state(ST_IDLE);
    } else if (strncmp(cmd, "ERROR", 5) == 0 && state != ST_IDLE) {
        const char *why = (cmd[5] == ':') ? cmd + 6 : "ESP32 error";
        show_error(*why ? why : "ESP32 error");
    }
}

/* ================= Public API ================= */
void app_init(void) {
    oled_init();
    leds_off();
    HAL_UART_Receive_IT(&huart1, &rxByte, 1);
    enter_state(ST_IDLE);
}

void app_loop(void) {
    uint32_t now = HAL_GetTick();

    /* 1. Button pressed (flag set by the EXTI interrupt) */
    if (btnPressed) {
        btnPressed = 0;
        if (state == ST_IDLE) {
            requestStart = now;
            enter_state(ST_LISTENING);
            send_start();
        }
    }

    /* 2. Command received from the ESP32 */
    if (cmdReady) {
        char local[sizeof(cmdBuf)];
        __disable_irq();
        memcpy(local, cmdBuf, sizeof(local));
        cmdReady = 0;
        __enable_irq();
        handle_command(local);
    }

    /* 3. Per-state timing and blinking */
    uint32_t elapsed = now - stateStart;
    switch (state) {
    case ST_IDLE:
        led_set(LED_BLUE_PIN, (elapsed / BLINK_IDLE_MS) % 2 == 0);
        break;

    case ST_LISTENING: {
        int digit = 3 - (int)(elapsed / 1000);           /* 3, 2, 1 */
        if (digit >= 1 && digit != shownDigit) {
            shownDigit = digit;
            oled_countdown(digit);
        }
        if (elapsed >= LISTEN_MS) enter_state(ST_PROCESSING);
        break;
    }

    case ST_PROCESSING:
        led_set(LED_YELLOW_PIN, (elapsed / BLINK_PROC_MS) % 2 == 0);
        break;

    case ST_ERROR:
        if (elapsed >= ERROR_SHOW_MS) enter_state(ST_IDLE);
        break;

    default:
        break;
    }

    /* 4. Safety timeout if the ESP32 never answers */
    if (state != ST_IDLE && state != ST_ERROR && (now - requestStart) > REQUEST_TIMEOUT) {
        show_error("Timeout");
    }
}

/* ================= Interrupt callbacks ================= */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
    if (GPIO_Pin == BTN_PIN) {
        uint32_t now = HAL_GetTick();
        if (now - lastBtnTick > DEBOUNCE_MS) {           /* debounce */
            lastBtnTick = now;
            btnPressed = 1;
        }
    }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART1) {
        char c = (char)rxByte;
        if (c == '\n') {
            rxBuf[rxLen] = 0;
            if (rxLen > 0) {
                memcpy(cmdBuf, rxBuf, rxLen + 1);
                cmdReady = 1;
            }
            rxLen = 0;
        } else if (c != '\r') {
            if (rxLen < sizeof(rxBuf) - 1) rxBuf[rxLen++] = c;
            else rxLen = 0;                              /* overflow: drop the line */
        }
        HAL_UART_Receive_IT(&huart1, &rxByte, 1);        /* keep listening */
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART1) {
        HAL_UART_Receive_IT(&huart1, &rxByte, 1);        /* recover from overrun/noise */
    }
}

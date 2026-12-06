/**
 * @file    lcd_i2c.c
 * @brief   Driver LCD HD44780 + PCF8574 (I2C) para STM32 HAL.
 */
#include "lcd_i2c.h"
#include <stdio.h>
#include <stdarg.h>

/* ---------- Bits del PCF8574 ---------- */
#define PIN_RS   0x01U
#define PIN_RW   0x02U
#define PIN_EN   0x04U
#define PIN_BL   0x08U

/* ---------- Comandos HD44780 ---------- */
#define CMD_CLEAR          0x01U
#define CMD_HOME           0x02U
#define CMD_ENTRY_MODE     0x04U
#define CMD_DISPLAY_CTRL   0x08U
#define CMD_SHIFT          0x10U
#define CMD_FUNCTION_SET   0x20U
#define CMD_SET_CGRAM      0x40U
#define CMD_SET_DDRAM      0x80U

/* Flags entry mode */
#define ENTRY_LEFT         0x02U
#define ENTRY_SHIFT_OFF    0x00U

/* Flags display control */
#define DISPLAY_ON         0x04U
#define CURSOR_ON          0x02U
#define BLINK_ON           0x01U

/* Flags shift */
#define SHIFT_DISPLAY      0x08U
#define SHIFT_RIGHT        0x04U
#define SHIFT_LEFT         0x00U

/* Flags function set */
#define MODE_4BIT          0x00U
#define LINES_2            0x08U
#define DOTS_5x8           0x00U

static const uint8_t ROW_OFFSETS[4] = { 0x00U, 0x40U, 0x14U, 0x54U };

/* =====================================================================
 *  Funciones de bajo nivel
 * ===================================================================== */

/* Envía un nibble alto (bits 7..4) con pulso de EN en una sola transacción.
 * A 100 kHz cada byte I2C tarda ~90 us, suficiente para el pulso EN (>450 ns)
 * y para el tiempo de ejecución de comandos normales (~37 us). */
static void lcd_write_nibble(LCD_HandleTypeDef *lcd, uint8_t nibble, uint8_t mode)
{
    uint8_t d = (nibble & 0xF0U) | mode | lcd->backlight;
    uint8_t buf[2] = { (uint8_t)(d | PIN_EN), (uint8_t)(d & ~PIN_EN) };
    HAL_I2C_Master_Transmit(lcd->hi2c, (uint16_t)(lcd->addr << 1), buf, 2, LCD_I2C_TIMEOUT_MS);
}

/* Envía un byte completo (2 nibbles) en una única transacción I2C de 4 bytes */
static void lcd_send(LCD_HandleTypeDef *lcd, uint8_t value, uint8_t mode)
{
    uint8_t hi = (value & 0xF0U)        | mode | lcd->backlight;
    uint8_t lo = ((value << 4) & 0xF0U) | mode | lcd->backlight;
    uint8_t buf[4] = {
        (uint8_t)(hi | PIN_EN), (uint8_t)(hi & ~PIN_EN),
        (uint8_t)(lo | PIN_EN), (uint8_t)(lo & ~PIN_EN)
    };
    HAL_I2C_Master_Transmit(lcd->hi2c, (uint16_t)(lcd->addr << 1), buf, 4, LCD_I2C_TIMEOUT_MS);
}

static inline void lcd_cmd(LCD_HandleTypeDef *lcd, uint8_t cmd)  { lcd_send(lcd, cmd, 0U); }
static inline void lcd_data(LCD_HandleTypeDef *lcd, uint8_t dat) { lcd_send(lcd, dat, PIN_RS); }

/* =====================================================================
 *  Inicialización
 * ===================================================================== */

uint8_t LCD_ScanAddress(I2C_HandleTypeDef *hi2c)
{
    for (uint8_t a = 0x08U; a < 0x78U; a++) {
        if (HAL_I2C_IsDeviceReady(hi2c, (uint16_t)(a << 1), 2, 5) == HAL_OK) {
            return a;
        }
    }
    return 0U;
}

LCD_Status LCD_Init(LCD_HandleTypeDef *lcd, I2C_HandleTypeDef *hi2c,
                    uint8_t addr7bit, uint8_t cols, uint8_t rows)
{
    if (lcd == NULL || hi2c == NULL) return LCD_ERROR;

    lcd->hi2c      = hi2c;
    lcd->addr      = addr7bit;
    lcd->cols      = cols;
    lcd->rows      = (rows > 4U) ? 4U : rows;
    lcd->backlight = PIN_BL;

    if (HAL_I2C_IsDeviceReady(hi2c, (uint16_t)(addr7bit << 1), 3, 10) != HAL_OK) {
        return LCD_NOT_FOUND;
    }

    /* Espera de arranque del LCD (>40 ms tras VCC > 2.7 V) */
    HAL_Delay(50);

    /* Todas las líneas a 0 (con backlight) */
    uint8_t zero = lcd->backlight;
    HAL_I2C_Master_Transmit(hi2c, (uint16_t)(addr7bit << 1), &zero, 1, LCD_I2C_TIMEOUT_MS);
    HAL_Delay(10);

    /* Secuencia de reset para entrar en modo 4 bits (datasheet HD44780, fig. 24) */
    lcd_write_nibble(lcd, 0x30U, 0U); HAL_Delay(5);
    lcd_write_nibble(lcd, 0x30U, 0U); HAL_Delay(1);
    lcd_write_nibble(lcd, 0x30U, 0U); HAL_Delay(1);
    lcd_write_nibble(lcd, 0x20U, 0U); HAL_Delay(1);   /* Modo 4 bits */

    /* Function set: 4 bits, 2 líneas, 5x8 */
    lcd_cmd(lcd, CMD_FUNCTION_SET | MODE_4BIT | ((lcd->rows > 1U) ? LINES_2 : 0U) | DOTS_5x8);

    /* Display OFF */
    lcd->displayCtrl = 0U;
    lcd_cmd(lcd, CMD_DISPLAY_CTRL | lcd->displayCtrl);

    LCD_Clear(lcd);

    /* Entry mode: incremento, sin desplazamiento */
    lcd->entryMode = ENTRY_LEFT | ENTRY_SHIFT_OFF;
    lcd_cmd(lcd, CMD_ENTRY_MODE | lcd->entryMode);

    /* Display ON, cursor OFF, blink OFF */
    lcd->displayCtrl = DISPLAY_ON;
    lcd_cmd(lcd, CMD_DISPLAY_CTRL | lcd->displayCtrl);

    return LCD_OK;
}

/* =====================================================================
 *  API pública
 * ===================================================================== */

void LCD_Clear(LCD_HandleTypeDef *lcd)
{
    lcd_cmd(lcd, CMD_CLEAR);
    HAL_Delay(2);                      /* 1.52 ms */
}

void LCD_Home(LCD_HandleTypeDef *lcd)
{
    lcd_cmd(lcd, CMD_HOME);
    HAL_Delay(2);
}

void LCD_SetCursor(LCD_HandleTypeDef *lcd, uint8_t col, uint8_t row)
{
    if (row >= lcd->rows) row = lcd->rows - 1U;
    if (col >= lcd->cols) col = lcd->cols - 1U;
    lcd_cmd(lcd, CMD_SET_DDRAM | (uint8_t)(col + ROW_OFFSETS[row]));
}

void LCD_PutChar(LCD_HandleTypeDef *lcd, char c)
{
    lcd_data(lcd, (uint8_t)c);
}

void LCD_Print(LCD_HandleTypeDef *lcd, const char *str)
{
    while (*str) {
        lcd_data(lcd, (uint8_t)*str++);
    }
}

void LCD_PrintAt(LCD_HandleTypeDef *lcd, uint8_t col, uint8_t row, const char *str)
{
    LCD_SetCursor(lcd, col, row);
    LCD_Print(lcd, str);
}

void LCD_Printf(LCD_HandleTypeDef *lcd, const char *fmt, ...)
{
    char buf[41];                      /* Máx. 40 caracteres por línea DDRAM */
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    LCD_Print(lcd, buf);
}

void LCD_ClearLine(LCD_HandleTypeDef *lcd, uint8_t row)
{
    LCD_SetCursor(lcd, 0, row);
    for (uint8_t i = 0; i < lcd->cols; i++) lcd_data(lcd, ' ');
    LCD_SetCursor(lcd, 0, row);
}

void LCD_Backlight(LCD_HandleTypeDef *lcd, bool on)
{
    lcd->backlight = on ? PIN_BL : 0U;
    uint8_t d = lcd->backlight;
    HAL_I2C_Master_Transmit(lcd->hi2c, (uint16_t)(lcd->addr << 1), &d, 1, LCD_I2C_TIMEOUT_MS);
}

static void lcd_update_ctrl(LCD_HandleTypeDef *lcd, uint8_t flag, bool on)
{
    if (on) lcd->displayCtrl |= flag;
    else    lcd->displayCtrl &= (uint8_t)~flag;
    lcd_cmd(lcd, CMD_DISPLAY_CTRL | lcd->displayCtrl);
}

void LCD_Display(LCD_HandleTypeDef *lcd, bool on) { lcd_update_ctrl(lcd, DISPLAY_ON, on); }
void LCD_Cursor (LCD_HandleTypeDef *lcd, bool on) { lcd_update_ctrl(lcd, CURSOR_ON,  on); }
void LCD_Blink  (LCD_HandleTypeDef *lcd, bool on) { lcd_update_ctrl(lcd, BLINK_ON,   on); }

void LCD_ScrollLeft(LCD_HandleTypeDef *lcd)  { lcd_cmd(lcd, CMD_SHIFT | SHIFT_DISPLAY | SHIFT_LEFT);  }
void LCD_ScrollRight(LCD_HandleTypeDef *lcd) { lcd_cmd(lcd, CMD_SHIFT | SHIFT_DISPLAY | SHIFT_RIGHT); }

void LCD_CreateChar(LCD_HandleTypeDef *lcd, uint8_t location, const uint8_t charmap[8])
{
    location &= 0x07U;
    lcd_cmd(lcd, CMD_SET_CGRAM | (uint8_t)(location << 3));
    for (uint8_t i = 0; i < 8U; i++) {
        lcd_data(lcd, charmap[i]);
    }
    lcd_cmd(lcd, CMD_SET_DDRAM);       /* Volver a DDRAM */
}


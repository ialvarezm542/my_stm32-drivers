/**
 * @file    lcd_i2c.h
 * @brief   Driver LCD HD44780 (16x2 / 20x4) mediante backpack I2C PCF8574
 *          para STM32 (HAL). Probado para la familia STM32C0 (STM32C092RC).
 *
 * Mapeo típico del backpack PCF8574:
 *   P0 = RS, P1 = RW, P2 = EN, P3 = Backlight, P4..P7 = D4..D7
 *
 * Direcciones I2C típicas (7 bits):
 *   PCF8574  -> 0x27 (A2..A0 = 1)   ... 0x20
 *   PCF8574A -> 0x3F (A2..A0 = 1)   ... 0x38
 */
#ifndef LCD_I2C_H
#define LCD_I2C_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32c0xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

/* ---------- Configuración ---------- */
#define LCD_I2C_TIMEOUT_MS   10U

/* ---------- Estados de retorno ---------- */
typedef enum {
    LCD_OK = 0,
    LCD_ERROR,
    LCD_NOT_FOUND
} LCD_Status;

/* ---------- Handle ---------- */
typedef struct {
    I2C_HandleTypeDef *hi2c;   /* Puntero al I2C de CubeMX (p.ej. &hi2c1) */
    uint8_t  addr;             /* Dirección 7 bits (0x27, 0x3F...)       */
    uint8_t  cols;             /* 16                                     */
    uint8_t  rows;             /* 2                                      */
    uint8_t  backlight;        /* Uso interno                            */
    uint8_t  displayCtrl;      /* Uso interno                            */
    uint8_t  entryMode;        /* Uso interno                            */
} LCD_HandleTypeDef;

/* ---------- API ---------- */
LCD_Status LCD_Init(LCD_HandleTypeDef *lcd, I2C_HandleTypeDef *hi2c,
                    uint8_t addr7bit, uint8_t cols, uint8_t rows);
uint8_t    LCD_ScanAddress(I2C_HandleTypeDef *hi2c);   /* 0 si no encuentra */

void LCD_Clear(LCD_HandleTypeDef *lcd);
void LCD_Home(LCD_HandleTypeDef *lcd);
void LCD_SetCursor(LCD_HandleTypeDef *lcd, uint8_t col, uint8_t row);

void LCD_PutChar(LCD_HandleTypeDef *lcd, char c);
void LCD_Print(LCD_HandleTypeDef *lcd, const char *str);
void LCD_PrintAt(LCD_HandleTypeDef *lcd, uint8_t col, uint8_t row, const char *str);
void LCD_Printf(LCD_HandleTypeDef *lcd, const char *fmt, ...);
void LCD_ClearLine(LCD_HandleTypeDef *lcd, uint8_t row);

void LCD_Backlight(LCD_HandleTypeDef *lcd, bool on);
void LCD_Display(LCD_HandleTypeDef *lcd, bool on);
void LCD_Cursor(LCD_HandleTypeDef *lcd, bool on);
void LCD_Blink(LCD_HandleTypeDef *lcd, bool on);

void LCD_ScrollLeft(LCD_HandleTypeDef *lcd);
void LCD_ScrollRight(LCD_HandleTypeDef *lcd);

/* Carácter personalizado: location 0..7, charmap[8] (5 bits por fila) */
void LCD_CreateChar(LCD_HandleTypeDef *lcd, uint8_t location, const uint8_t charmap[8]);

#ifdef __cplusplus
}
#endif

#endif /* LCD_I2C_H */

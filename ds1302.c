/*
 * ds1302.c
 *
 *  Created on: Dec 6, 2026
 *      Author: srvtzp6a
 */


#include "ds1302.h"

static void ds_delay(void){
	for (volatile int i = 0; i < 5; i++){__NOP();
	}
	}

static void io_set_input(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin   = DS_IO_Pin;
    g.Mode  = GPIO_MODE_INPUT;
    g.Pull  = GPIO_NOPULL;          /* El DS1302 ya tiene un pull-down interno en I/O */
    HAL_GPIO_Init(DS_IO_GPIO_Port, &g);
}

static void io_set_output(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin   = DS_IO_Pin;
    g.Mode  = GPIO_MODE_OUTPUT_PP;
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(DS_IO_GPIO_Port, &g);
}

static uint8_t bcd_to_dec(uint8_t bcd){
	return ((bcd >> 4) * 10) + (bcd & 0x0F);
}

static uint8_t dec_to_bcd(uint8_t dec)
{
    return ((dec / 10) << 4) | (dec % 10);
}


static void ds_write_byte(uint8_t dato)
{
	   for (uint8_t i = 0; i < 8; i++)
	    {
	        /* 1. Sacar el bit que toca (i = 0 -> bit 0, el LSB) */
	        uint8_t bit = (dato >> i) & 0x01;

	        /* 2. Poner ese bit en la línea I/O */
	        if (bit)
	            HAL_GPIO_WritePin(DS_IO_GPIO_Port, DS_IO_Pin, GPIO_PIN_SET);
	        else
	            HAL_GPIO_WritePin(DS_IO_GPIO_Port, DS_IO_Pin, GPIO_PIN_RESET);
	        ds_delay();

	        /* 3. Flanco de subida: aquí el DS1302 lee el bit */
	        HAL_GPIO_WritePin(DS_SCLK_GPIO_Port, DS_SCLK_Pin, GPIO_PIN_SET);
	        ds_delay();

	        /* 4. Bajar SCLK para preparar el siguiente bit */
	        HAL_GPIO_WritePin(DS_SCLK_GPIO_Port, DS_SCLK_Pin, GPIO_PIN_RESET);
	    }
	}

/* Lee un byte del DS1302, LSB primero.
 * Requisitos: CE = 1, comando ya enviado, SCLK = 0 e I/O como ENTRADA. */
static uint8_t ds_read_byte(void)
{
    uint8_t dato = 0;

    for (uint8_t i = 0; i < 8; i++)
    {
        /* 1. Leer el bit que ya está en la línea */
        if (HAL_GPIO_ReadPin(DS_IO_GPIO_Port, DS_IO_Pin) == GPIO_PIN_SET)
        {
            dato |= (1 << i);      /* Colocarlo en su posición (i = 0 -> LSB) */
        }

        /* 2. Pulso de reloj: al bajar SCLK, el DS1302 pone el siguiente bit */
        HAL_GPIO_WritePin(DS_SCLK_GPIO_Port, DS_SCLK_Pin, GPIO_PIN_SET);
        ds_delay();
        HAL_GPIO_WritePin(DS_SCLK_GPIO_Port, DS_SCLK_Pin, GPIO_PIN_RESET);
        ds_delay();                /* Dar tiempo a que el nuevo bit se estabilice */
    }

    return dato;
}

void DS1302_WriteReg(uint8_t cmd, uint8_t dato)
{
    io_set_output();                                              /* El STM32 controla I/O */
    HAL_GPIO_WritePin(DS_SCLK_GPIO_Port, DS_SCLK_Pin, GPIO_PIN_RESET); /* SCLK en bajo antes de CE */
    HAL_GPIO_WritePin(DS_CE_GPIO_Port, DS_CE_Pin, GPIO_PIN_SET);       /* Empieza la transferencia */
    ds_delay();

    ds_write_byte(cmd & 0xFE);    /* Comando con bit 0 = 0 (escritura) */
    ds_write_byte(dato);          /* Dato */

    HAL_GPIO_WritePin(DS_CE_GPIO_Port, DS_CE_Pin, GPIO_PIN_RESET);     /* Fin */
    ds_delay();
}

uint8_t DS1302_ReadReg(uint8_t cmd)
{
    uint8_t dato;

    io_set_output();
    HAL_GPIO_WritePin(DS_SCLK_GPIO_Port, DS_SCLK_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(DS_CE_GPIO_Port, DS_CE_Pin, GPIO_PIN_SET);
    ds_delay();

    ds_write_byte(cmd | 0x01);    /* Comando con bit 0 = 1 (lectura) */

    io_set_input();               /* Soltar la línea: ahora habla el DS1302 */
    dato = ds_read_byte();

    HAL_GPIO_WritePin(DS_CE_GPIO_Port, DS_CE_Pin, GPIO_PIN_RESET);
    io_set_output();              /* Dejar I/O como salida para la próxima vez */
    ds_delay();

    return dato;
}


uint8_t DS1302_GetSeconds(void)                   // pública
{
    return bcd_to_dec(DS1302_ReadReg(0x81) & 0x7F);
}

uint8_t DS1302_GetMinutes(void)
{
    uint8_t reg = DS1302_ReadReg(0x83);
    return bcd_to_dec(reg & 0x7F);
}

uint8_t DS1302_GetHours(void)
{
    uint8_t reg = DS1302_ReadReg(0x85);
    return bcd_to_dec(reg & 0x3F);
}


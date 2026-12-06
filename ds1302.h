/*
 * ds1302.h
 *
 *  Created on: Dec 6, 2026
 *      Author: srvtzp6a
 */

#ifndef INC_DS1302_H_
#define INC_DS1302_H_

#include "main.h"      /* HAL y los pines DS_CE, DS_SCLK y DS_IO de CubeMX */
#include <stdint.h>

void    DS1302_WriteReg(uint8_t cmd, uint8_t dato);
uint8_t DS1302_ReadReg(uint8_t cmd);
uint8_t DS1302_GetSeconds(void);
uint8_t DS1302_GetMinutes(void);

#endif /* INC_DS1302_H_ */

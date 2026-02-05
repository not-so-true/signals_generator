/**
  ******************************************************************************
  * @file           : eeprom.h
  * @brief          : Header for eeprom.c file.
  *
  EEPROM.h Using the HAL I2C Functions
  Author:   ControllersTech
  Updated:  Feb 16, 2021

  ******************************************************************************
  Copyright (C) 2017 ControllersTech.com

  This is a free software under the GNU license, you can redistribute it and/or
  modify it under the terms of the GNU General Public License version 3 as published
  by the Free Software Foundation. This software library is shared with public for
  educational purposes, without WARRANTY and Author is not liable for any damages
  caused directly or indirectly by this software, read more about this on the GNU
  General Public License.

  *****************************************************************************/

#include "stdint.h"
#include "stm32l0xx_hal.h"

/***************************** Constants Section ******************************/

#define EEPROM_ADDR 0xA0
#define EEPROM_ARB_PAGE 50

#define PAGE_SIZE 64     // in Bytes
#define PAGE_NUM  512    // number of pages

/**************************** Function Prototypes *****************************/

void EEPROM_Write (uint16_t page, uint16_t offset, uint8_t *data, uint16_t size);
void EEPROM_Read (uint16_t page, uint16_t offset, uint8_t *data, uint16_t size);
void EEPROM_PageErase (uint16_t page);

void EEPROM_Write_NUM (uint16_t page, uint16_t offset, float  fdata);
float EEPROM_Read_NUM (uint16_t page, uint16_t offset);


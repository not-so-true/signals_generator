/**
  ******************************************************************************
  * @file           : i2c-lcd.h
  * @brief          : Header for i2c-lcd.c file.

  lcd-i2c.h Using the HAL I2C Functions
  Author:   ControllersTech


  ******************************************************************************
  Copyright (C) 2017 ControllersTech.com

  This is a free software under the GNU license, you can redistribute it and/or
  modify it under the terms of the GNU General Public License version 3 as published
  by the Free Software Foundation. This software library is shared with public for
  educational purposes, without WARRANTY and Author is not liable for any damages
  caused directly or indirectly by this software, read more about this on the GNU
  General Public License.

  *****************************************************************************/

#include "main.h"

/***************************** Constants Section ******************************/

#define SLAVE_ADDRESS_LCD 0x4E // change this according to ur setup

/**************************** Function Prototypes *****************************/

void lcd_init (void);
void lcd_send_cmd (char cmd);
void lcd_send_data (char data);
void lcd_send_string (char *str);
void lcd_put_cur(int row, int col);
void lcd_clear (void);

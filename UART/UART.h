#ifndef UART_H
#define UART_H
#include "stdarg.h"
#include "stdio.h"
#include "string.h"
#include "stdint.h"
#include "stm32f1xx_hal.h"

void mPrint(const char*fomart,...);
extern UART_HandleTypeDef huart1;



#endif 
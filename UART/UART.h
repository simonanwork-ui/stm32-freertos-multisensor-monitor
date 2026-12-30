#ifndef UART_H
#define UART_H
#include "stdarg.h"
#include "stdio.h"
#include "string.h"
#include "stdint.h"
#include "stm32f1xx_hal.h"

extern volatile uint32_t txLockFail, txLengthFail, txTimeout, txFail;
void mPrint(const char *format, ...);
extern UART_HandleTypeDef huart1;



#endif

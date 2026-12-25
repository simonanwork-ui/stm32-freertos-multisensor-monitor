#ifndef DHT11_H
#define DHT11_H
#include "stdint.h"
#include "stm32f1xx_hal.h"
extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim2;
extern uint8_t int_Tem;
extern uint8_t int_Hum;
extern uint8_t float_Tem;
extern uint8_t float_Hum;
extern uint8_t CheckSum;
void delay_us(uint16_t time_us);
void delay_ms(uint16_t time_ms);
 void setToOutput(void);
 void setToInput(void);
uint8_t DHT11_Start(void);
uint8_t DHT11_Read_byte(uint8_t *res);
uint8_t DHT11_Handle(void);
#endif

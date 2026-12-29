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
void DHT11_TimingInit(void);
extern uint32_t dhtLowUs, dhtInputUs;
void DHT11_StartLow(void);
uint8_t DHT11_Read_byte(uint8_t *res);
typedef enum
{
    DHT_OK,
    DHT_ERR_RESPONSE_LOW,
    DHT_ERR_HUM_INT,
    DHT_ERR_HUM_DEC,
    DHT_ERR_TEMP_INT,
    DHT_ERR_TEMP_DEC,
    DHT_ERR_CHECKSUM_BYTE,
    DHT_ERR_CHECKSUM_MISMATCH,
    DHT_ERR_RANGE,
    DHT_ERR_RESPONSE_HIGH,
    DHT_ERR_DATA_LOW
} DHT_Status_t;

/* Call after StartLow and the start pulse delay. */
DHT_Status_t DHT11_Handle(void);
#endif

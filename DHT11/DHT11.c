#include "DHT11.h"

uint8_t int_Tem;
 uint8_t int_Hum;
 uint8_t float_Tem;
uint8_t float_Hum;
uint8_t CheckSum;

void delay_us(uint16_t time_us){
	HAL_TIM_Base_Start(&htim2);
	
	htim2.Instance->CNT=0;
	//delay time us
	while(htim2.Instance->CNT<time_us){
		
	}
	HAL_TIM_Base_Stop(&htim2);
}
void delay_ms(uint16_t time_ms){
	for(uint16_t i=0;i<time_ms;i++){
		delay_us(1000); 
	}
}
void setToOutput(void){

	GPIO_InitTypeDef GPIO_InitStruct = {0};
  GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}
void setToInput(void){
	GPIO_InitTypeDef GPIO_InitStruct = {0};
	GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}
static uint8_t DHT11_WaitPin(GPIO_PinState state, uint16_t timeout_us)
{
    __HAL_TIM_SET_COUNTER(&htim2, 0);
    HAL_TIM_Base_Start(&htim2);

    while(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) != state)
    {
        if(__HAL_TIM_GET_COUNTER(&htim2) >= timeout_us)
        {
            HAL_TIM_Base_Stop(&htim2);
            return 0;
        }
    }

    HAL_TIM_Base_Stop(&htim2);
    return 1;
}

uint8_t DHT11_Start(void)
{
    setToOutput();

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_RESET);
    HAL_Delay(20);

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_SET);
    setToInput();

    if(!DHT11_WaitPin(GPIO_PIN_RESET, 200)) return 0;
    if(!DHT11_WaitPin(GPIO_PIN_SET,   200)) return 0;
    if(!DHT11_WaitPin(GPIO_PIN_RESET, 200)) return 0;

    return 1;
}

uint8_t DHT11_Read_byte(uint8_t *res)
{
    uint8_t value = 0;

    for(uint8_t i = 0; i < 8; i++)
    {
        if(!DHT11_WaitPin(GPIO_PIN_SET, 120)) return 0;

        delay_us(50);

        if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_SET)
        {
            value = (value << 1) | 1;
        }
        else
        {
            value = (value << 1);
        }

        if(!DHT11_WaitPin(GPIO_PIN_RESET, 120)) return 0;
    }

    *res = value;
    return 1;
}

uint8_t DHT11_Handle(void)
{
    if(!DHT11_Start()) return 0;
    if(!DHT11_Read_byte(&int_Hum)) return 0;
    if(!DHT11_Read_byte(&float_Hum)) return 0;
    if(!DHT11_Read_byte(&int_Tem)) return 0;
    if(!DHT11_Read_byte(&float_Tem)) return 0;
    if(!DHT11_Read_byte(&CheckSum)) return 0;

    return 1;
}

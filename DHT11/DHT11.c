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

/* 64 MHz core, unsigned cycle deltas support intervals below 67 s. */
uint32_t dhtLowUs, dhtInputUs;
static uint32_t lowStartCycles;

void DHT11_TimingInit(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void DHT11_StartLow(void)
{
    setToOutput();

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_RESET);
    lowStartCycles = DWT->CYCCNT;
}

static DHT_Status_t DHT11_WaitResponse(void)
{

    uint32_t released, inputReady;
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_SET);
    released = DWT->CYCCNT;
    setToInput();
    inputReady = DWT->CYCCNT;
    dhtLowUs = (released - lowStartCycles + 32U) / 64U;
    dhtInputUs = (inputReady - released + 32U) / 64U;

    if(!DHT11_WaitPin(GPIO_PIN_RESET, 200)) return DHT_ERR_RESPONSE_LOW;
    if(!DHT11_WaitPin(GPIO_PIN_SET,   200)) return DHT_ERR_RESPONSE_HIGH;
    if(!DHT11_WaitPin(GPIO_PIN_RESET, 200)) return DHT_ERR_DATA_LOW;

    return DHT_OK;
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

DHT_Status_t DHT11_Handle(void)
{
    DHT_Status_t response = DHT11_WaitResponse();
    if(response != DHT_OK) return response;
    if(!DHT11_Read_byte(&int_Hum)) return DHT_ERR_HUM_INT;
    if(!DHT11_Read_byte(&float_Hum)) return DHT_ERR_HUM_DEC;
    if(!DHT11_Read_byte(&int_Tem)) return DHT_ERR_TEMP_INT;
    if(!DHT11_Read_byte(&float_Tem)) return DHT_ERR_TEMP_DEC;
    if(!DHT11_Read_byte(&CheckSum)) return DHT_ERR_CHECKSUM_BYTE;

    return DHT_OK;
}

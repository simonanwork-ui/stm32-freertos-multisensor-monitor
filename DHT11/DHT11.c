#include "DHT11.h"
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
void setToOutput(){

	GPIO_InitTypeDef GPIO_InitStruct = {0};
  GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}
void setToInput(){
	GPIO_InitTypeDef GPIO_InitStruct = {0};
	GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}
void DHT11_Start(){
	setToOutput();
	HAL_GPIO_WritePin(GPIOA,GPIO_PIN_1,1);
	HAL_GPIO_WritePin(GPIOA,GPIO_PIN_1,0);
	HAL_Delay(20);
	HAL_GPIO_WritePin(GPIOA,GPIO_PIN_1,1);
	setToInput();
	while(HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_1)==1){} //doi xuong 0
	while(HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_1)==0){} //doi len 1
	while(HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_1)==1){} //doi xuong 0
	//->40bit bat dau truyen
	//cos the them funtion check loi xem dht11 co loi k
}
uint8_t DHT11_Read_byte(){
	uint8_t res=0,i=0;
	for(i=0;i<8;i++){
	while(HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_1)==0){} //doi len 1
	delay_us(50);
	if(HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_1)==1){
	//bit 1
		res=(res<<1)|(1<<0);
	}
	else{
	//bit 0
		res=(res<<1)&~(1<<0);
	}
	while(HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_1)==1){} //doi xuong 0 
	}
	//res:8 bit(1byte)
	return res;
}
uint8_t int_Tem=0;
uint8_t int_Hum=0;
uint8_t float_Tem=0;
uint8_t float_Hum=0;
uint8_t CheckSum=0;
void DHT11_Handle(){
	DHT11_Start();
	//4byte intHum,floatHum intTem,floatTem and 1byte checksum
	int_Hum=DHT11_Read_byte();
	float_Hum=DHT11_Read_byte();
	int_Tem=DHT11_Read_byte();
	float_Tem=DHT11_Read_byte();
	CheckSum=DHT11_Read_byte();
}
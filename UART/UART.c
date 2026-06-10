#include "UART.h"

void mPrint(const char*fomart,...){
	char buff[40];
	for(uint8_t i=0;i<40;i++){
	buff[i]=0;
	}
	va_list args;
	va_start(args, fomart);
	vsnprintf(buff, sizeof(buff), fomart, args);
	va_end(args);
	HAL_UART_Transmit(&huart1,( uint8_t*)buff,strlen(buff),1000);
}
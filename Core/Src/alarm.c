#include "main.h"
#include "alarm.h"

/* PA7 buzzer is active low. PA5 LED is active high. */
void Alarm_Set(unsigned active)
{
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, active ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, active ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

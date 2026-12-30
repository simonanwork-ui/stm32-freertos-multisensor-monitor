#include "UART.h"
#include "cmsis_os.h"

extern osMutexId uartTxMutexHandle;

volatile uint32_t txLockFail, txLengthFail, txTimeout, txFail;

/* Blocking TX only. The UART mutex spans formatting and the last byte. */
void mPrint(const char *format, ...)
{
    /* One buffer for all callers. Hold the mutex until blocking TX returns. */
    static char buff[256];
    va_list args;
    int length;

    if (uartTxMutexHandle == NULL ||
        osMutexWait(uartTxMutexHandle, 100) != osOK)
    {
        taskENTER_CRITICAL();
        ++txLockFail;
        taskEXIT_CRITICAL();
        return;
    }

    va_start(args, format);
    length = vsnprintf(buff, sizeof(buff), format, args);
    va_end(args);

    if (length > 0 && (size_t)length < sizeof(buff))
    {
        HAL_StatusTypeDef result = HAL_UART_Transmit(&huart1, (uint8_t *)buff, (uint16_t)length, 50);
        if (result == HAL_TIMEOUT) ++txTimeout;
        else if (result != HAL_OK) ++txFail;
    }
    else ++txLengthFail;
    osMutexRelease(uartTxMutexHandle);
}

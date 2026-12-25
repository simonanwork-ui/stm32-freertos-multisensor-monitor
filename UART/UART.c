#include "UART.h"
#include "cmsis_os.h"

extern osMutexId myMutex01Handle;

/* Task context only. Serialize complete lines from logger, monitor and telemetry. */
void mPrint(const char *format, ...)
{
    char buff[256];
    va_list args;
    int length;

    if (myMutex01Handle == NULL ||
        osMutexWait(myMutex01Handle, osWaitForever) != osOK)
    {
        return;
    }

    va_start(args, format);
    length = vsnprintf(buff, sizeof(buff), format, args);
    va_end(args);

    if (length > 0 && (size_t)length < sizeof(buff))
    {
        HAL_UART_Transmit(&huart1, (uint8_t *)buff, (uint16_t)length, 1000);
    }
    /* Drop an oversized line instead of transmitting truncated JSON. */
    osMutexRelease(myMutex01Handle);
}

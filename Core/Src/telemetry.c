#include "telemetry.h"
#include "UART.h"

/* V1: one line, nine fields. A retained measurement needs its validity bit. */
void Telemetry_Send(const Snapshot *frame, uint32_t now)
{
    mPrint("DATA:{\"temp\":%.1f,\"hum\":%.1f,\"pitch\":%.2f,\"roll\":%.2f,"
               "\"warn\":%lu,\"tick\":%lu,\"reason\":%u,"
               "\"dht11_data_ok\":%u,\"mpu6050_data_ok\":%u}\r\n",
               frame->source[0].a, frame->source[0].b, frame->source[1].a, frame->source[1].b,
               (unsigned long)frame->warnCount, (unsigned long)now, (unsigned)frame->reason,
               (unsigned)frame->source[0].valid, (unsigned)frame->source[1].valid);
}

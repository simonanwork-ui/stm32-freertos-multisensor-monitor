#ifndef TELEMETRY_H
#define TELEMETRY_H
#include "sensor_types.h"
void Telemetry_Send(const Snapshot *frame, uint32_t now);
#endif

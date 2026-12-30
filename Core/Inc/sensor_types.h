#ifndef SENSOR_TYPES_H
#define SENSOR_TYPES_H

#include <stdint.h>

/* Sampling and deadline times in ticks (1 kHz). */
typedef enum { SENSOR_DHT11, SENSOR_MPU6050 } SensorType_t;
typedef struct {
    SensorType_t type;
    uint32_t seq, tick, valid;
    float a, b;
} SensorData_t;

typedef struct {
    uint32_t seq, lastValid, valid;
    float a, b;
} Reading;

typedef struct {
    Reading source[2];
    uint32_t reason, warnCount, lastAlert;
} Snapshot;

enum {
    TEMP_HIGH = 1, PITCH_HIGH = 2, PITCH_LOW = 4, ROLL_HIGH = 8, ROLL_LOW = 16
};

#endif

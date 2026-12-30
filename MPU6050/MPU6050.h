#ifndef MPU6050_H
#define MPU6050_H
#include "stdint.h"
#include "stm32f1xx_hal.h"
#include "math.h"
extern I2C_HandleTypeDef hi2c1;
extern float AX,AY,AZ,GX,GY,GZ;
extern int16_t ax,ay,az,gx,gy,gz;
extern float pitch, roll;
#define ADD 0xD0 //0x68<<1
uint8_t MPU6050_Init(void);
uint8_t MPU6050_ReadG(void);
uint8_t MPU6050_ReadA(void);
void MPU6050_ApplyCalibration(void);
void MPU6050_UpdateTilt(uint32_t elapsedMs);
#endif

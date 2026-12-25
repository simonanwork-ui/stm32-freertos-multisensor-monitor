#include "MPU6050.h"

int16_t ax=0,ay=0,az=0,gx=0,gy=0,gz=0;
float AX,AY,AZ,GX,GY,GZ;
float pitch=0;
float roll=0;

uint8_t MPU6050_Init(void)
{
    uint8_t check = 0;
    uint8_t mData;

    if(HAL_I2C_Mem_Read(&hi2c1, ADD, 0x75, 1, &check, 1, 50) != HAL_OK)
    {
        return 0;
    }

    if(check != 0x68)
    {
        return 0;
    }

    mData = 0x00;
    if(HAL_I2C_Mem_Write(&hi2c1, ADD, 0x6B, 1, &mData, 1, 50) != HAL_OK) return 0;

    mData = 0x07;
    if(HAL_I2C_Mem_Write(&hi2c1, ADD, 0x19, 1, &mData, 1, 50) != HAL_OK) return 0;

    mData = 0x00;
    if(HAL_I2C_Mem_Write(&hi2c1, ADD, 0x1B, 1, &mData, 1, 50) != HAL_OK) return 0;

    mData = 0x00;
    if(HAL_I2C_Mem_Write(&hi2c1, ADD, 0x1C, 1, &mData, 1, 50) != HAL_OK) return 0;

    return 1;
}

uint8_t MPU6050_ReadG(void)
{
    uint8_t mDataG[6] = {0};

    if(HAL_I2C_Mem_Read(&hi2c1, ADD, 0x43, 1, mDataG, 6, 50) != HAL_OK)
    {
        return 0;
    }

    gx = (int16_t)(mDataG[0] << 8 | mDataG[1]);
    gy = (int16_t)(mDataG[2] << 8 | mDataG[3]);
    gz = (int16_t)(mDataG[4] << 8 | mDataG[5]);

    GX = (float)gx / 131.0f;
    GY = (float)gy / 131.0f;
    GZ = (float)gz / 131.0f;

    return 1;
}

uint8_t MPU6050_ReadA(void)
{
    uint8_t mDataA[6] = {0};

    if(HAL_I2C_Mem_Read(&hi2c1, ADD, 0x3B, 1, mDataA, 6, 50) != HAL_OK)
    {
        return 0;
    }

    ax = (int16_t)(mDataA[0] << 8 | mDataA[1]);
    ay = (int16_t)(mDataA[2] << 8 | mDataA[3]);
    az = (int16_t)(mDataA[4] << 8 | mDataA[5]);

    AX = (float)ax / 16384.0f;
    AY = (float)ay / 16384.0f;
    AZ = (float)az / 16384.0f;

    return 1;
}
void filter(float AX, float AY, float AZ, float GX, float GY, float GZ)
{
    float dt = 0.02f;   // vì task MPU6050 osDelay(20)

    float accPitch = atan2f(AY, sqrtf(AX * AX + AZ * AZ)) * 57.2958f;
    float accRoll  = atan2f(-AX, sqrtf(AY * AY + AZ * AZ)) * 57.2958f;

    pitch = 0.98f * (pitch + GY * dt) + 0.02f * accPitch;
    roll  = 0.98f * (roll  + GX * dt) + 0.02f * accRoll;
}

#include "MPU6050.h"

#define MPU_I2C_TIMEOUT_MS 5U

int16_t ax=0,ay=0,az=0,gx=0,gy=0,gz=0;
float AX,AY,AZ,GX,GY,GZ;
float pitch=0;
float roll=0;

/* Allow STOP to finish, but avoid the HAL 25 ms BUSY wait on a stuck bus. */
static uint8_t MPU6050_BusReady(void)
{
    uint32_t start = HAL_GetTick();
    while (__HAL_I2C_GET_FLAG(&hi2c1, I2C_FLAG_BUSY) == SET)
    {
        if ((HAL_GetTick() - start) >= 2U) return 0;
    }
    return 1;
}

uint8_t MPU6050_Init(void)
{
    uint8_t check = 0;
    uint8_t mData;

    if (!MPU6050_BusReady()) return 0;
    if(HAL_I2C_Mem_Read(&hi2c1, ADD, 0x75, 1, &check, 1, MPU_I2C_TIMEOUT_MS) != HAL_OK)
    {
        return 0;
    }

    if(check != 0x68)
    {
        return 0;
    }

    mData = 0x00;
    if (!MPU6050_BusReady()) return 0;
    if(HAL_I2C_Mem_Write(&hi2c1, ADD, 0x6B, 1, &mData, 1, MPU_I2C_TIMEOUT_MS) != HAL_OK) return 0;

    mData = 0x07;
    if (!MPU6050_BusReady()) return 0;
    if(HAL_I2C_Mem_Write(&hi2c1, ADD, 0x19, 1, &mData, 1, MPU_I2C_TIMEOUT_MS) != HAL_OK) return 0;

    mData = 0x00;
    if (!MPU6050_BusReady()) return 0;
    if(HAL_I2C_Mem_Write(&hi2c1, ADD, 0x1B, 1, &mData, 1, MPU_I2C_TIMEOUT_MS) != HAL_OK) return 0;

    mData = 0x00;
    if (!MPU6050_BusReady()) return 0;
    if(HAL_I2C_Mem_Write(&hi2c1, ADD, 0x1C, 1, &mData, 1, MPU_I2C_TIMEOUT_MS) != HAL_OK) return 0;

    return 1;
}

uint8_t MPU6050_ReadG(void)
{
    uint8_t mDataG[6] = {0};

    if (!MPU6050_BusReady()) return 0;
    if(HAL_I2C_Mem_Read(&hi2c1, ADD, 0x43, 1, mDataG, 6, MPU_I2C_TIMEOUT_MS) != HAL_OK)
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

    if (!MPU6050_BusReady()) return 0;
    if(HAL_I2C_Mem_Read(&hi2c1, ADD, 0x3B, 1, mDataA, 6, MPU_I2C_TIMEOUT_MS) != HAL_OK)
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

/* Board-specific six-face fit in g and stationary gyro offsets in deg/s.
   Apply once per fresh pair. Raw register readings remain available. */
static void MPU6050_ApplyCalibration(void)
{
    AX = (AX - 0.031135f) / 0.995285f;
    AY = (AY + 0.008540f) / 0.995620f;
    AZ = (AZ - 0.117945f) / 1.010325f;
    GX -= 2.008915f;
    GY -= 0.103275f;
    GZ += 1.348880f;
}

void MPU6050_UpdateTilt(uint32_t elapsedMs)
{
    /* Preserve the V1 angle labels. Y tilt rotates around X, negative X around Y. */
    float accPitch = atan2f(AY, sqrtf(AX * AX + AZ * AZ)) * 57.2958f;
    float accRoll  = atan2f(-AX, sqrtf(AY * AY + AZ * AZ)) * 57.2958f;
    float dt, alpha;

    /* Never integrate a stale rate across a reset or a gap beyond MPU freshness. */
    if (elapsedMs == 0U || elapsedMs > 200U)
    {
        pitch = accPitch;
        roll = accRoll;
        return;
    }

    dt = (float)elapsedMs * 0.001f;
    /* 0.98 s time constant preserves the nominal 0.98 weight at 20 ms. */
    alpha = 0.98f / (0.98f + dt);
    pitch = alpha * (pitch + GX * dt) + (1.0f - alpha) * accPitch;
    roll  = alpha * (roll  + GY * dt) + (1.0f - alpha) * accRoll;
}

#include "MPU6050.h"

int16_t ax=0,ay=0,az=0,gx=0,gy=0,gz=0;
float AX,AY,AZ,GX,GY,GZ;
float pitch=0;
float roll=0;

void MPU6050_Init(void){
	uint8_t check;
	uint8_t mData;
	HAL_I2C_Mem_Read(&hi2c1,ADD,0x75,1,&check, 1,1000);
	if(check==0x68){
	mData=0x00;
	HAL_I2C_Mem_Write(&hi2c1,ADD,0x6B,1,&mData,1,1000);
	mData=0x07;
	HAL_I2C_Mem_Write(&hi2c1,ADD,0x19,1,&mData,1,1000);
	mData=0x00; //G
	HAL_I2C_Mem_Write(&hi2c1,ADD,0x1B,1,&mData,1,1000);
	mData=0x00; //A
	HAL_I2C_Mem_Write(&hi2c1,ADD,0x1C,1,&mData,1,1000);
	}
}
void MPU6050_ReadG(void){
	uint8_t mDataG[6];
	HAL_I2C_Mem_Read(&hi2c1,ADD,0x43,1,mDataG,6,1000);
	gx=(int16_t)(mDataG[0]<<8|mDataG[1]);
	gy=(int16_t)(mDataG[2]<<8|mDataG[3]);
	gz=(int16_t)(mDataG[4]<<8|mDataG[5]);
	GX=(float)gx/131.0;
	GY=(float)gy/131.0;
	GZ=(float)gz/131.0;
}

void MPU6050_ReadA(void){
	uint8_t mDataA[6];
	HAL_I2C_Mem_Read(&hi2c1,ADD,0x3B,1,mDataA,6,1000);
	ax=(int16_t)(mDataA[0]<<8|mDataA[1]);
	ay=(int16_t)(mDataA[2]<<8|mDataA[3]);
	az=(int16_t)(mDataA[4]<<8|mDataA[5]);
	AX=(float)ax/16384.0;
	AY=(float)ay/16384.0;
	AZ=(float)az/16384.0;
}
void filter(float AX, float AY, float AZ, float GX, float GY, float GZ)
{
    float dt = 0.02f;   // vì task MPU6050 osDelay(20)

    float accPitch = atan2f(AY, sqrtf(AX * AX + AZ * AZ)) * 57.2958f;
    float accRoll  = atan2f(-AX, sqrtf(AY * AY + AZ * AZ)) * 57.2958f;

    pitch = 0.98f * (pitch + GY * dt) + 0.02f * accPitch;
    roll  = 0.98f * (roll  + GX * dt) + 0.02f * accRoll;
}

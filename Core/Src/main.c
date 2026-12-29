/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "UART.h"
#include "DHT11.h"
#include "MPU6050.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define EVT_DHT11_OK          (1 << 0)
#define EVT_MPU6050_OK        (1 << 1)
#define EVT_UART_OK           (1 << 2)
#define EVT_WARNING_OK        (1 << 3)

#define EVT_DHT11_ERROR       (1 << 4)
#define EVT_MPU6050_ERROR     (1 << 5)
#define EVT_QUEUE_ERROR       (1 << 6)

#define EVT_SYSTEM_READY      (1 << 7)
#define EVT_WARNING_ACTIVE    (1 << 8)



#define WARN_REASON_NONE        0
#define WARN_REASON_TEMP_HIGH   (1 << 0)
#define WARN_REASON_PITCH_HIGH  (1 << 1)
#define WARN_REASON_PITCH_LOW   (1 << 2)
#define WARN_REASON_ROLL_HIGH   (1 << 3)
#define WARN_REASON_ROLL_LOW    (1 << 4)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart1;
EventGroupHandle_t systemEventGroupHandle;
EventBits_t eventA;

osThreadId TaskDHT11Handle;
osThreadId TaskMPU6050Handle;
osThreadId TaskUARTHandle;
osThreadId TaskWarningHandle;
osThreadId TaskMonitorHandle;
osMailQId myQueue01Handle;
osMutexId myMutex01Handle;
osSemaphoreId myBinarySem01Handle;
osThreadId TaskTelemetryHandle;
/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM2_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_I2C1_Init(void);
void DHT11_data(void const * argument);
void MPU6050_data(void const * argument);
void UART_data(void const * argument);
void Warning_task(void const * argument);
void Monitor_task(void const * argument);
void Telemetry_task(void const * argument);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */


typedef enum
{
	SENSOR_DHT11,
	SENSOR_MPU6050
}SensorType_t;

typedef struct
	{
		SensorType_t type;
		float temp;
		float hum;
		float pitch;
		float roll;
}SensorData_t;

volatile uint32_t hbDHT11 = 0;
volatile uint32_t hbMPU6050 = 0;
volatile uint32_t hbLogger = 0;
volatile uint32_t hbAlert = 0;

volatile uint32_t warnCount = 0;
volatile uint32_t lastAlertTick = 0;
volatile uint8_t latestWarnReason = WARN_REASON_NONE;

volatile float latestTemp = 0.0f;
volatile float latestHum = 0.0f;
volatile float latestPitch = 0.0f;
volatile float latestRoll = 0.0f;
volatile uint8_t latestWarning = 0;

volatile uint8_t dht11DataOk = 0;
volatile uint8_t mpu6050DataOk = 0;

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();
  DHT11_TimingInit();
  MX_USART1_UART_Init();
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */
	HAL_TIM_Base_Start_IT(&htim1);
	HAL_TIM_Base_Start_IT(&htim2);

  /* USER CODE END 2 */

  /* Create the mutex(es) */
  /* definition and creation of myMutex01 */
  osMutexDef(myMutex01);
  myMutex01Handle = osMutexCreate(osMutex(myMutex01));

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* Create the semaphores(s) */
  /* definition and creation of myBinarySem01 */
  osSemaphoreDef(myBinarySem01);
  myBinarySem01Handle = osSemaphoreCreate(osSemaphore(myBinarySem01), 1);
	osSemaphoreWait(myBinarySem01Handle, 0);
  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* definition and creation of myQueue01 */
  osMailQDef(myQueue01, 14, SensorData_t);
  myQueue01Handle = osMailCreate(osMailQ(myQueue01), NULL);

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* definition and creation of TaskDHT11 */
  osThreadDef(TaskDHT11, DHT11_data, osPriorityNormal, 1, 128);
  TaskDHT11Handle = osThreadCreate(osThread(TaskDHT11), NULL);

  /* definition and creation of TaskMPU6050 */
  osThreadDef(TaskMPU6050, MPU6050_data, osPriorityHigh, 1, 128);
  TaskMPU6050Handle = osThreadCreate(osThread(TaskMPU6050), NULL);

  /* definition and creation of TaskUART */
  osThreadDef(TaskUART, UART_data, osPriorityAboveNormal, 1, 258);
  TaskUARTHandle = osThreadCreate(osThread(TaskUART), NULL);

  /* definition and creation of TaskWarning */
  osThreadDef(TaskWarning, Warning_task, osPriorityRealtime, 1, 128);
  TaskWarningHandle = osThreadCreate(osThread(TaskWarning), NULL);

	osThreadDef(TaskMonitor, Monitor_task, osPriorityNormal, 1, 256);
  TaskMonitorHandle = osThreadCreate(osThread(TaskMonitor), NULL);

  osThreadDef(TaskTelemetry, Telemetry_task, osPriorityNormal, 1, 256);
  TaskTelemetryHandle = osThreadCreate(osThread(TaskTelemetry), NULL);

  /* USER CODE BEGIN RTOS_THREADS */
	systemEventGroupHandle = xEventGroupCreate();
	if(systemEventGroupHandle == NULL)
		{
			Error_Handler();
		}
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

  /* USER CODE END 3 */
}
	}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI_DIV2;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL16;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 63999;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 499;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */

  /* USER CODE END TIM1_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 63;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 65535;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5|GPIO_PIN_7, GPIO_PIN_RESET);
  /* Keep DHT11 DATA idle high until the first intentional LOW pulse. */
  GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PA5 PA7 */
  GPIO_InitStruct.Pin = GPIO_PIN_5|GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);


  /*Configure GPIO pin : PA2 */
  GPIO_InitStruct.Pin = GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/* USER CODE BEGIN Header_DHT11_data */
/**
  * @brief  Function implementing the TaskDHT11 thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_DHT11_data */
void DHT11_data(void const * argument)
{
    SensorData_t *data;
    DHT_Status_t status;
    uint32_t sample = 0;
    uint8_t checksumCalc;

    /* Let the sensor stabilize before the first start pulse. */
    osDelay(1500);

    while(1)
    {
        uint32_t start, duration;

        DHT11_StartLow();
        osDelay(20);

        vTaskSuspendAll();
        start = HAL_GetTick();
        status = DHT11_Handle();
        duration = HAL_GetTick() - start;
        xTaskResumeAll();

        if (status == DHT_OK)
        {
            checksumCalc = (uint8_t)(int_Hum + float_Hum + int_Tem + float_Tem);
            if (CheckSum != checksumCalc)
                status = DHT_ERR_CHECKSUM_MISMATCH;
            else if (int_Tem > 50 || int_Hum > 100)
                status = DHT_ERR_RANGE;
        }

        ++sample;
        mPrint("DHT11 sample=%lu T1=%lu T2=%lu status=%u duration_ms=%lu\r\n",
               (unsigned long)sample, (unsigned long)dhtLowUs, (unsigned long)dhtInputUs,
               (unsigned int)status, (unsigned long)duration);

        hbDHT11 = (uint32_t)xTaskGetTickCount();

        if (status == DHT_OK)
        {
            latestTemp = int_Tem + float_Tem / 10.0f;
            latestHum  = int_Hum + float_Hum / 10.0f;
            dht11DataOk = 1;

            xEventGroupSetBits(systemEventGroupHandle, EVT_DHT11_OK);
            xEventGroupClearBits(systemEventGroupHandle, EVT_DHT11_ERROR);

            data = osMailAlloc(myQueue01Handle, 100);
            if(data != NULL)
            {
                data->type = SENSOR_DHT11;
                data->temp = latestTemp;
                data->hum = latestHum;
                data->pitch = 0;
                data->roll = 0;
                osMailPut(myQueue01Handle, data);
            }
            else
            {
                xEventGroupSetBits(systemEventGroupHandle, EVT_QUEUE_ERROR);
            }
        }
        else
        {
            dht11DataOk = 0;
            xEventGroupClearBits(systemEventGroupHandle, EVT_DHT11_OK);
            xEventGroupSetBits(systemEventGroupHandle, EVT_DHT11_ERROR);
        }

        osDelay(1000);
    }
}

/* USER CODE BEGIN Header_MPU6050_data */
/**
* @brief Function implementing the TaskMPU6050 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_MPU6050_data */
void MPU6050_data(void const * argument)
{
    SensorData_t *data;

    uint8_t online = 0;
    uint8_t retry = 0;

    while(1)
    {
        hbMPU6050++;

        if (!online)
        {
            /* Only reset the peripheral on a delayed retry. */
            if (retry)
            {
                if (HAL_I2C_DeInit(&hi2c1) != HAL_OK ||
                    HAL_I2C_Init(&hi2c1) != HAL_OK)
                {
                    osDelay(1000);
                    continue;
                }
            }
            online = MPU6050_Init();
            if (online)
            {
                osDelay(100);
                continue;
            }
        }

        if (online && MPU6050_ReadG() && MPU6050_ReadA())
        {
            filter(AX, AY, AZ, GX, GY, GZ);

            latestPitch = pitch;
            latestRoll  = roll;
            mpu6050DataOk = 1;

            xEventGroupSetBits(systemEventGroupHandle, EVT_MPU6050_OK);
            xEventGroupClearBits(systemEventGroupHandle, EVT_MPU6050_ERROR);

            data = osMailAlloc(myQueue01Handle, 100);
            if(data != NULL)
            {
                data->type = SENSOR_MPU6050;
                data->pitch = latestPitch;
                data->roll = latestRoll;
                data->temp = 0;
                data->hum = 0;
                osMailPut(myQueue01Handle, data);
            }
            else
            {
                xEventGroupSetBits(systemEventGroupHandle, EVT_QUEUE_ERROR);
            }
        }
        else
        {
            latestPitch = 0.0f;
            latestRoll  = 0.0f;
            mpu6050DataOk = 0;

            xEventGroupClearBits(systemEventGroupHandle, EVT_MPU6050_OK);
            xEventGroupSetBits(systemEventGroupHandle, EVT_MPU6050_ERROR);

            online = 0;
            retry = 1;
            osDelay(1000);
            continue;
        }

        osDelay(20);
    }
}

/* USER CODE BEGIN Header_UART_data */
/**
* @brief Function implementing the TaskUART thread.
* @param argument: Not used
* @retval None
*/
#define TEMP_LIMIT_ON     40.0f
#define TEMP_LIMIT_OFF    38.0f

#define TILT_LIMIT_ON     35.0f
#define TILT_LIMIT_OFF    30.0f

/* USER CODE END Header_UART_data */
void UART_data(void const * argument)
{
  /* USER CODE BEGIN UART_data */
    osEvent event;
    SensorData_t *receiver;
    SensorData_t LatestData = {SENSOR_DHT11, 0, 0, 0, 0};
    uint8_t warningActive = 0;
    uint8_t systemReadyPrinted = 0;

    xEventGroupSetBits(systemEventGroupHandle, EVT_UART_OK);

    while(1)
    {
        hbLogger++;

        event = osMailGet(myQueue01Handle, 10);
        if(event.status == osEventMail)
        {
            receiver = event.value.p;

            if(receiver->type == SENSOR_DHT11)
            {
                LatestData.temp = receiver->temp;
                LatestData.hum  = receiver->hum;
            }
            else if(receiver->type == SENSOR_MPU6050)
            {
                LatestData.pitch = receiver->pitch;
                LatestData.roll  = receiver->roll;
            }

            osMailFree(myQueue01Handle, receiver);
        }

        eventA = xEventGroupGetBits(systemEventGroupHandle);

        if(systemReadyPrinted == 0)
        {
            if((eventA & EVT_DHT11_OK) &&
               (eventA & EVT_MPU6050_OK) &&
               (eventA & EVT_UART_OK) &&
               (eventA & EVT_WARNING_OK))
            {
                xEventGroupSetBits(systemEventGroupHandle, EVT_SYSTEM_READY);

                mPrint("SYSTEM READY\r\n");
                mPrint("DHT11 OK\r\n");
                mPrint("MPU6050 OK\r\n");
                mPrint("UART TASK OK\r\n");
                mPrint("WARNING TASK OK\r\n");

                systemReadyPrinted = 1;
            }
        }

        if(eventA & EVT_DHT11_ERROR)
        {
            mPrint("ERROR: DHT11 READ/CHECKSUM ERROR\r\n");
            xEventGroupClearBits(systemEventGroupHandle, EVT_DHT11_ERROR);
        }

        if(eventA & EVT_MPU6050_ERROR)
        {
            mPrint("ERROR: MPU6050 I2C READ ERROR\r\n");
            xEventGroupClearBits(systemEventGroupHandle, EVT_MPU6050_ERROR);
        }

        if(eventA & EVT_QUEUE_ERROR)
        {
            mPrint("ERROR: MAIL QUEUE ALLOC FAILED\r\n");
            xEventGroupClearBits(systemEventGroupHandle, EVT_QUEUE_ERROR);
        }

        uint8_t warningOnCondition =
            ((LatestData.temp >= TEMP_LIMIT_ON) ||
             (LatestData.pitch >= TILT_LIMIT_ON) ||
             (LatestData.pitch <= -TILT_LIMIT_ON) ||
             (LatestData.roll  >= TILT_LIMIT_ON) ||
             (LatestData.roll  <= -TILT_LIMIT_ON));

        uint8_t warningOffCondition =
            ((LatestData.temp <= TEMP_LIMIT_OFF) &&
             (LatestData.pitch <= TILT_LIMIT_OFF) &&
             (LatestData.pitch >= -TILT_LIMIT_OFF) &&
             (LatestData.roll  <= TILT_LIMIT_OFF) &&
             (LatestData.roll  >= -TILT_LIMIT_OFF));

        if(warningActive == 0 && warningOnCondition)
        {
            warningActive = 1;

            latestWarnReason = WARN_REASON_NONE;

            if(LatestData.temp >= TEMP_LIMIT_ON)
            {
                latestWarnReason |= WARN_REASON_TEMP_HIGH;
            }

            if(LatestData.pitch >= TILT_LIMIT_ON)
            {
                latestWarnReason |= WARN_REASON_PITCH_HIGH;
            }

            if(LatestData.pitch <= -TILT_LIMIT_ON)
            {
                latestWarnReason |= WARN_REASON_PITCH_LOW;
            }

            if(LatestData.roll >= TILT_LIMIT_ON)
            {
                latestWarnReason |= WARN_REASON_ROLL_HIGH;
            }

            if(LatestData.roll <= -TILT_LIMIT_ON)
            {
                latestWarnReason |= WARN_REASON_ROLL_LOW;
            }

            warnCount++;
            lastAlertTick = (uint32_t)xTaskGetTickCount();

            xEventGroupSetBits(systemEventGroupHandle, EVT_WARNING_ACTIVE);

            mPrint("WARNING ACTIVE\r\n");
            mPrint("Reason code = %u\r\n", latestWarnReason);
            mPrint("Temp = %f   Hum = %f\r\n", LatestData.temp, LatestData.hum);
            mPrint("Pitch = %f   Roll = %f\r\n", LatestData.pitch, LatestData.roll);

            osStatus semStatus = osSemaphoreRelease(myBinarySem01Handle);

            if(semStatus == osOK)
            {
                mPrint("\nWARNING SEMAPHORE RELEASE OK\r\n");
            }
            else
            {
                mPrint("WARNING SEMAPHORE RELEASE FAIL\r\n");
            }
        }
        else if(warningActive == 1 && warningOffCondition)
        {
            warningActive = 0;
            latestWarnReason = WARN_REASON_NONE;

            xEventGroupClearBits(systemEventGroupHandle, EVT_WARNING_ACTIVE);

            mPrint("WARNING CLEARED\r\n");
            mPrint("System OK\r\n");
        }
    }
  /* USER CODE END UART_data */
}


  /* USER CODE END UART_data */

/* USER CODE BEGIN Header_Warning_task */
/**
* @brief Function implementing the TaskWarning thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_Warning_task */
#define BUZZER_ON()   HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_RESET)
#define BUZZER_OFF()  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET)
#define LED_ON()   HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET)
#define LED_OFF()  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET)

void Warning_task(void const * argument)
{
  /* USER CODE BEGIN Warning_task */
	xEventGroupSetBits(systemEventGroupHandle,EVT_WARNING_OK);
	BUZZER_OFF();
	LED_OFF();
  /* Infinite loop */
  while(1)
  {
		hbAlert++;
    if(osSemaphoreWait(myBinarySem01Handle, 1000) == osOK)
        {
					xEventGroupSetBits(systemEventGroupHandle,EVT_WARNING_ACTIVE);
          for(int i = 0; i < 10; i++)
      {
        BUZZER_ON();
				LED_ON();
        osDelay(100);
        BUZZER_OFF();
				LED_OFF();
        osDelay(100);
      }
        }

  }
  /* USER CODE END Warning_task */
}

/* USER CODE END Header_Monitor_task */
void Monitor_task(void const * argument)
{
  /* USER CODE BEGIN Monitor_task */
	uint32_t lastHbDHT11 = 0;
    uint32_t lastHbMPU6050 = 0;
    uint32_t lastHbLogger = 0;
    uint32_t lastHbAlert = 0;

    while(1)
    {
        uint32_t tickMs;
        uint32_t heapFree;

        uint32_t dhtStack;
        uint32_t mpuStack;
        uint32_t loggerStack;
        uint32_t alertStack;
        uint32_t monitorStack;

        const char *dhtAlive;
        const char *mpuAlive;
        const char *loggerAlive;
        const char *alertAlive;
        const char *monitorAlive;

        uint32_t nowHbDHT11;
        uint32_t nowHbMPU6050;
        uint32_t nowHbLogger;
        uint32_t nowHbAlert;

        uint32_t lastAlertAgo;

        tickMs = (uint32_t)xTaskGetTickCount();
        heapFree = (uint32_t)xPortGetFreeHeapSize();

        dhtStack = (uint32_t)uxTaskGetStackHighWaterMark((TaskHandle_t)TaskDHT11Handle);
        mpuStack = (uint32_t)uxTaskGetStackHighWaterMark((TaskHandle_t)TaskMPU6050Handle);
        loggerStack = (uint32_t)uxTaskGetStackHighWaterMark((TaskHandle_t)TaskUARTHandle);
        alertStack = (uint32_t)uxTaskGetStackHighWaterMark((TaskHandle_t)TaskWarningHandle);
        monitorStack = (uint32_t)uxTaskGetStackHighWaterMark((TaskHandle_t)TaskMonitorHandle);

        nowHbDHT11 = hbDHT11;
        nowHbMPU6050 = hbMPU6050;
        nowHbLogger = hbLogger;
        nowHbAlert = hbAlert;

        if(nowHbDHT11 != lastHbDHT11)
        {
            dhtAlive = "OK";
        }
        else
        {
            dhtAlive = "ERROR";
        }

        if(nowHbMPU6050 != lastHbMPU6050)
        {
            mpuAlive = "OK";
        }
        else
        {
            mpuAlive = "ERROR";
        }

        if(nowHbLogger != lastHbLogger)
        {
            loggerAlive = "OK";
        }
        else
        {
            loggerAlive = "ERROR";
        }

        if(nowHbAlert != lastHbAlert)
        {
            alertAlive = "OK";
        }
        else
        {
            alertAlive = "ERROR";
        }

        monitorAlive = "OK";

        lastHbDHT11 = nowHbDHT11;
        lastHbMPU6050 = nowHbMPU6050;
        lastHbLogger = nowHbLogger;
        lastHbAlert = nowHbAlert;

        if(lastAlertTick == 0)
        {
            lastAlertAgo = 0;
        }
        else
        {
            lastAlertAgo = tickMs - lastAlertTick;
        }

        mPrint("\r\n===== RTOS MONITOR =====\r\n");
        mPrint("Tick: %lu ms\r\n", tickMs);
        mPrint("Heap free: %lu bytes\r\n", heapFree);
        mPrint("\r\n");

        mPrint("Task        StackLeft   Alive\r\n");
        mPrint("DHT11       %lu         %s\r\n", dhtStack, dhtAlive);
        mPrint("MPU6050     %lu         %s\r\n", mpuStack, mpuAlive);
        mPrint("Logger      %lu         %s\r\n", loggerStack, loggerAlive);
        mPrint("Alert       %lu         %s\r\n", alertStack, alertAlive);
        mPrint("Monitor     %lu         %s\r\n", monitorStack, monitorAlive);
        mPrint("\r\n");

        mPrint("Warn count : %lu\r\n", warnCount);

        if(lastAlertTick == 0)
        {
            mPrint("Last alert : none\r\n");
        }
        else
        {
            mPrint("Last alert : %lu ms ago\r\n", lastAlertAgo);
        }

        mPrint("========================\r\n");

        osDelay(5000);
    }

  }



void Telemetry_task(void const * argument)
{
    while(1)
    {
        mPrint("DATA:{\"temp\":%.1f,\"hum\":%.1f,\"pitch\":%.2f,\"roll\":%.2f,"
               "\"warn\":%lu,\"tick\":%lu,\"reason\":%u,"
               "\"dht11_data_ok\":%u,\"mpu6050_data_ok\":%u}\r\n",
               latestTemp,
               latestHum,
               latestPitch,
               latestRoll,
               (unsigned long)warnCount,
               (unsigned long)osKernelSysTick(),
               latestWarnReason,
               dht11DataOk,
               mpu6050DataOk);

        osDelay(1000);
    }
}
  /* USER CODE END Monitor_task */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM4 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM4)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

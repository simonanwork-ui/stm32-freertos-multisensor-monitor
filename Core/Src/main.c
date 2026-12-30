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
#include "sensor_state.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define P0_DHT_WORDS 128
#define EVT_DHT11_OK          (1 << 0)
#define EVT_MPU6050_OK        (1 << 1)
#define EVT_EVALUATOR_OK           (1 << 2)
#define EVT_WARNING_OK        (1 << 3)

#define EVT_DHT11_ERROR       (1 << 4)
#define EVT_MPU6050_ERROR     (1 << 5)
#define EVT_QUEUE_ERROR       (1 << 6)

#define EVT_SYSTEM_READY      (1 << 7)
#define EVT_WARNING_ACTIVE    (1 << 8)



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

osThreadId TaskDHT11Handle;
osThreadId TaskMPU6050Handle;
osThreadId TaskEvaluatorHandle;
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
void SensorEvaluator(void const * argument);
void Warning_task(void const * argument);
void Monitor_task(void const * argument);
void Telemetry_task(void const * argument);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* Retain the fault in SRAM for SWD. No allocation, printf or RTOS calls here. */
volatile uint32_t p0Fault;
TaskHandle_t volatile p0FaultTask;
static void P0_Stop(const char *msg)
{
    __disable_irq();
    GPIOA->BSRR = GPIO_PIN_7 | ((uint32_t)GPIO_PIN_5 << 16);
    while (*msg)
    {
        uint32_t limit = 100000U;
        while (!(USART1->SR & USART_SR_TXE) && --limit) {}
        if (!limit) break;
        USART1->DR = (uint8_t)*msg++;
    }
    for (;;) { __NOP(); }
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)name;
    p0FaultTask = task;
    p0Fault = 1;
    P0_Stop(task == TaskDHT11Handle ? "\r\nP0_STOP STACK DHT11\r\n" :
            task == TaskTelemetryHandle ? "\r\nP0_STOP STACK Telemetry\r\n" :
            task == TaskMonitorHandle ? "\r\nP0_STOP STACK Monitor\r\n" :
            task == TaskEvaluatorHandle ? "\r\nP0_STOP STACK Logger\r\n" :
            task == TaskWarningHandle ? "\r\nP0_STOP STACK Alert\r\n" :
            task == TaskMPU6050Handle ? "\r\nP0_STOP STACK MPU6050\r\n" :
            "\r\nP0_STOP STACK unknown\r\n");
}

void vApplicationMallocFailedHook(void)
{
    p0Fault = 2;
    P0_Stop("\r\nP0_STOP MALLOC\r\n");
}


static osMutexId snapshotLock;
static Snapshot published;
static volatile uint32_t producerSeq[2];
static volatile uint32_t mailAllocErrors, mailPutErrors, mailFreeErrors, alarmMerged;
static volatile uint32_t dhtErrors, dhtLastStatus, missedFrames;
static volatile uint32_t monitorLate;

/* One writer per entry. Copy both fields together under a short critical section. */
enum { DHT_TASK, MPU_TASK, EVAL_TASK, ALERT_TASK, MON_TASK, TX_TASK, TASKS };
typedef struct { uint32_t tick, started; } Progress;
static Progress progress[TASKS];
static const uint32_t deadlines[TASKS] = {3000, 2500, 500, 3500, 7000, 2500};

static void Beat(unsigned id)
{
    uint32_t now = xTaskGetTickCount();
    taskENTER_CRITICAL();
    progress[id].tick = now;
    progress[id].started = 1;
    taskEXIT_CRITICAL();
}

static const char *Health(unsigned id)
{
    Progress p;
    taskENTER_CRITICAL();
    p = progress[id];
    taskEXIT_CRITICAL();
    if (!p.started) return xTaskGetTickCount() > deadlines[id] ? "ERROR" : "STARTING";
    return xTaskGetTickCount() - p.tick <= deadlines[id] ? "OK" : "ERROR";
}

static void Require(int ok, uint32_t code)
{
    if (!ok) {
        p0Fault = code;
        P0_Stop("\r\nP0_STOP INIT_OR_LOCK\r\n");
    }
}

/* No queue wait, I/O or formatting under this mutex. */
static void CopySnapshot(Snapshot *out, const Snapshot *in)
{
    Require(osMutexWait(snapshotLock, 20) == osOK, 30);
    *out = *in;
    Require(osMutexRelease(snapshotLock) == osOK, 31);
}

static void MailError(volatile uint32_t *counter)
{
    taskENTER_CRITICAL();
    ++*counter;
    taskEXIT_CRITICAL();
    /* Sticky since boot, independent of current sensor health. */
    xEventGroupSetBits(systemEventGroupHandle, EVT_QUEUE_ERROR);
}

static void ReturnBlock(SensorData_t *block)
{
    if (osMailFree(myQueue01Handle, block) != osOK) MailError(&mailFreeErrors);
}

static void SendReading(SensorType_t id, uint32_t valid, float a, float b)
{
    const EventBits_t ok = id == SENSOR_DHT11 ? EVT_DHT11_OK : EVT_MPU6050_OK;
    const EventBits_t err = id == SENSOR_DHT11 ? EVT_DHT11_ERROR : EVT_MPU6050_ERROR;
    uint32_t tick = xTaskGetTickCount();
    uint32_t seq = ++producerSeq[id];
    SensorData_t *block;
    xEventGroupClearBits(systemEventGroupHandle, valid ? err : ok);
    xEventGroupSetBits(systemEventGroupHandle, valid ? ok : err);
    block = osMailAlloc(myQueue01Handle, 0);
    if (!block) {
        MailError(&mailAllocErrors);
        return;
    }
    block->type = id;
    block->tick = tick;
    block->seq = seq;
    block->valid = valid;
    block->a = a;
    block->b = b;
    /* Until put succeeds the producer still owns this block. */
    if (osMailPut(myQueue01Handle, block) != osOK) {
        ReturnBlock(block);
        MailError(&mailPutErrors);
    }
}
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
	Require(HAL_TIM_Base_Start_IT(&htim1) == HAL_OK, 23);
	Require(HAL_TIM_Base_Start_IT(&htim2) == HAL_OK, 24);

  /* USER CODE END 2 */

  /* Create the mutex(es) */
  /* definition and creation of myMutex01 */
  osMutexDef(myMutex01);
  myMutex01Handle = osMutexCreate(osMutex(myMutex01));

  /* USER CODE BEGIN RTOS_MUTEX */
  Require(myMutex01Handle != NULL, 10);
  osMutexDef(sensorSnapshot);
  snapshotLock = osMutexCreate(osMutex(sensorSnapshot));
  Require(snapshotLock != NULL, 11);
  /* USER CODE END RTOS_MUTEX */

  /* Create the semaphores(s) */
  /* definition and creation of myBinarySem01 */
  osSemaphoreDef(myBinarySem01);
  myBinarySem01Handle = osSemaphoreCreate(osSemaphore(myBinarySem01), 1);
  Require(myBinarySem01Handle != NULL, 12);
  Require(osSemaphoreWait(myBinarySem01Handle, 0) == osOK, 13);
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
  Require(myQueue01Handle != NULL, 14);
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* definition and creation of TaskDHT11 */
  osThreadDef(TaskDHT11, DHT11_data, osPriorityNormal, 1, P0_DHT_WORDS);
  TaskDHT11Handle = osThreadCreate(osThread(TaskDHT11), NULL);
  Require(TaskDHT11Handle != NULL, 15);

  /* definition and creation of TaskMPU6050 */
  osThreadDef(TaskMPU6050, MPU6050_data, osPriorityHigh, 1, 128);
  TaskMPU6050Handle = osThreadCreate(osThread(TaskMPU6050), NULL);
  Require(TaskMPU6050Handle != NULL, 16);

  /* definition and creation of TaskEvaluator */
  osThreadDef(TaskEvaluator, SensorEvaluator, osPriorityAboveNormal, 1, 258);
  TaskEvaluatorHandle = osThreadCreate(osThread(TaskEvaluator), NULL);
  Require(TaskEvaluatorHandle != NULL, 17);

  /* definition and creation of TaskWarning */
  osThreadDef(TaskWarning, Warning_task, osPriorityRealtime, 1, 128);
  TaskWarningHandle = osThreadCreate(osThread(TaskWarning), NULL);
  Require(TaskWarningHandle != NULL, 18);

	osThreadDef(TaskMonitor, Monitor_task, osPriorityNormal, 1, 256);
  TaskMonitorHandle = osThreadCreate(osThread(TaskMonitor), NULL);
  Require(TaskMonitorHandle != NULL, 19);

  osThreadDef(TaskTelemetry, Telemetry_task, osPriorityNormal, 1, 256);
  TaskTelemetryHandle = osThreadCreate(osThread(TaskTelemetry), NULL);
  Require(TaskTelemetryHandle != NULL, 20);

  /* USER CODE BEGIN RTOS_THREADS */
	systemEventGroupHandle = xEventGroupCreate();
	Require(systemEventGroupHandle != NULL, 21);
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* Start scheduler */
  osKernelStart();
  Require(0, 22);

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
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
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
    DHT_Status_t status;
    uint8_t checksumCalc;

    /* Let the sensor stabilize before the first start pulse. */
    osDelay(1500);

    while(1)
    {
        DHT11_StartLow();
        osDelay(20);

        vTaskSuspendAll();
        status = DHT11_Handle();
        xTaskResumeAll();

        if (status == DHT_OK)
        {
            checksumCalc = (uint8_t)(int_Hum + float_Hum + int_Tem + float_Tem);
            if (CheckSum != checksumCalc)
                status = DHT_ERR_CHECKSUM_MISMATCH;
            else if (int_Tem > 50 || int_Hum > 100)
                status = DHT_ERR_RANGE;
        }

        Beat(DHT_TASK);
        dhtLastStatus = status;
        if (status != DHT_OK) ++dhtErrors;
        if (status == DHT_OK)
            SendReading(SENSOR_DHT11, 1, int_Tem + float_Tem / 10.0f, int_Hum + float_Hum / 10.0f);
        else
            SendReading(SENSOR_DHT11, 0, 0, 0);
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
    uint8_t online = 0;
    uint8_t retry = 0;
    uint8_t haveSample = 0;
    uint32_t lastSample = 0;

    while(1)
    {
        Beat(MPU_TASK);

        if (!online)
        {
            /* Only reset the peripheral on a delayed retry. */
            if (retry)
            {
                if (HAL_I2C_DeInit(&hi2c1) != HAL_OK ||
                    HAL_I2C_Init(&hi2c1) != HAL_OK)
                {
                    SendReading(SENSOR_MPU6050, 0, 0, 0);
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
            /* Unsigned subtraction also covers the 32-bit RTOS tick wrap. */
            uint32_t tick = xTaskGetTickCount();
            uint32_t elapsed = haveSample ? (tick - lastSample) * portTICK_PERIOD_MS : 0U;
            MPU6050_UpdateTilt(elapsed);
            lastSample = tick;
            haveSample = 1;

            SendReading(SENSOR_MPU6050, 1, pitch, roll);
        }
        else
        {
            SendReading(SENSOR_MPU6050, 0, 0, 0);
            haveSample = 0;
            online = 0;
            retry = 1;
            osDelay(1000);
            continue;
        }

        osDelay(20);
    }
}

/* USER CODE BEGIN Header_SensorEvaluator */
void SensorEvaluator(void const *argument)
{
    Snapshot current = {0};
    uint32_t wasReady = 0;
    xEventGroupSetBits(systemEventGroupHandle, EVT_EVALUATOR_OK);
    for (;;) {
        osEvent ev = osMailGet(myQueue01Handle, 10);
        uint32_t now = xTaskGetTickCount();
        uint32_t previous = current.reason;
        int rising = 0;
        uint32_t ready;
        Beat(EVAL_TASK);
        Expire(&current, now);
        if (ev.status == osEventMail) {
            SensorData_t *m = ev.value.p;
            rising = Evaluate(&current, m, now);
            ReturnBlock(m);
        }
        if (rising) {
            /* One running burst plus one pending burst. Extra edges coalesce. */
            if (osSemaphoreRelease(myBinarySem01Handle) != osOK) ++alarmMerged;
        }
        if (previous != current.reason) {
            if (current.reason) xEventGroupSetBits(systemEventGroupHandle, EVT_WARNING_ACTIVE);
            else xEventGroupClearBits(systemEventGroupHandle, EVT_WARNING_ACTIVE);
        }
        ready = current.source[0].valid && current.source[1].valid &&
                (xEventGroupGetBits(systemEventGroupHandle) & EVT_WARNING_OK);
        if (ready != wasReady) {
            if (ready) xEventGroupSetBits(systemEventGroupHandle, EVT_SYSTEM_READY);
            else xEventGroupClearBits(systemEventGroupHandle, EVT_SYSTEM_READY);
            wasReady = ready;
        }
        CopySnapshot(&published, &current);
    }
}
/* USER CODE END SensorEvaluator */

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
		Beat(ALERT_TASK);
    if(osSemaphoreWait(myBinarySem01Handle, 1000) == osOK)
        {
          for(int i = 0; i < 10; i++)
      {
        Beat(ALERT_TASK);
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

/* USER CODE BEGIN Header_Monitor_task */
void Monitor_task(void const *argument)
{
    static Snapshot diagnostic;
    TickType_t base = xTaskGetTickCount();
    for (;;) {
        uint32_t now;
        vTaskDelayUntil(&base, 5000);
        Beat(MON_TASK);
        CopySnapshot(&diagnostic, &published);
        now = xTaskGetTickCount();
        Expire(&diagnostic, now);
        mPrint("\r\n===== RTOS MONITOR =====\r\n");
        mPrint("Tick: %lu ms\r\n", (unsigned long)now);
        mPrint("Heap free: %lu bytes\r\n", (unsigned long)xPortGetFreeHeapSize());
        mPrint("P0 words=%u log=0 minHeap=%lu telemetry=%lu\r\n",
               (unsigned)P0_DHT_WORDS, (unsigned long)xPortGetMinimumEverFreeHeapSize(),
               (unsigned long)uxTaskGetStackHighWaterMark(TaskTelemetryHandle));
        mPrint("Task        StackLeft   Alive\r\n");
        /* Keep the Logger label for the V1 dashboard. */
        mPrint("DHT11       %lu         %s\r\n", (unsigned long)uxTaskGetStackHighWaterMark(TaskDHT11Handle), Health(DHT_TASK));
        mPrint("MPU6050     %lu         %s\r\n", (unsigned long)uxTaskGetStackHighWaterMark(TaskMPU6050Handle), Health(MPU_TASK));
        mPrint("Logger      %lu         %s\r\n", (unsigned long)uxTaskGetStackHighWaterMark(TaskEvaluatorHandle), Health(EVAL_TASK));
        mPrint("Alert       %lu         %s\r\n", (unsigned long)uxTaskGetStackHighWaterMark(TaskWarningHandle), Health(ALERT_TASK));
        mPrint("Monitor     %lu         %s\r\n", (unsigned long)uxTaskGetStackHighWaterMark(TaskMonitorHandle), monitorLate ? "ERROR" : "OK");
        mPrint("Telemetry   %lu         %s\r\n", (unsigned long)uxTaskGetStackHighWaterMark(TaskTelemetryHandle), Health(TX_TASK));
        mPrint("Warn count : %lu\r\n", (unsigned long)diagnostic.warnCount);
        if (diagnostic.warnCount)
            mPrint("Last alert : %lu ms ago\r\n", (unsigned long)(now - diagnostic.lastAlert));
        else mPrint("Last alert : none\r\n");
        mPrint("DHT seq=%lu valid=%u lastValid=%lu errors=%lu status=%lu\r\n",
               (unsigned long)diagnostic.source[0].seq, (unsigned)diagnostic.source[0].valid,
               (unsigned long)diagnostic.source[0].lastValid, (unsigned long)dhtErrors, (unsigned long)dhtLastStatus);
        mPrint("MPU seq=%lu valid=%u lastValid=%lu\r\n", (unsigned long)diagnostic.source[1].seq,
               (unsigned)diagnostic.source[1].valid, (unsigned long)diagnostic.source[1].lastValid);
        mPrint("Mail allocFail=%lu putFail=%lu freeFail=%lu semFail=%lu\r\n",
               (unsigned long)mailAllocErrors, (unsigned long)mailPutErrors,
               (unsigned long)mailFreeErrors, (unsigned long)alarmMerged);
        mPrint("TX lock=%lu length=%lu timeout=%lu error=%lu skipped=%lu\r\n",
               (unsigned long)txLockFail, (unsigned long)txLengthFail, (unsigned long)txTimeout,
               (unsigned long)txFail, (unsigned long)missedFrames);
        mPrint("========================\r\n");
    }
}

void Telemetry_task(void const *argument)
{
    static Snapshot frame;
    TickType_t base = xTaskGetTickCount();
    for (;;) {
        uint32_t now;
        vTaskDelayUntil(&base, 1000);
        Beat(TX_TASK);
        CopySnapshot(&frame, &published);
        now = xTaskGetTickCount();
        Expire(&frame, now);
        mPrint("DATA:{\"temp\":%.1f,\"hum\":%.1f,\"pitch\":%.2f,\"roll\":%.2f,"
               "\"warn\":%lu,\"tick\":%lu,\"reason\":%u,"
               "\"dht11_data_ok\":%u,\"mpu6050_data_ok\":%u}\r\n",
               frame.source[0].a, frame.source[0].b, frame.source[1].a, frame.source[1].b,
               (unsigned long)frame.warnCount, (unsigned long)now, (unsigned)frame.reason,
               (unsigned)frame.source[0].valid, (unsigned)frame.source[1].valid);
        monitorLate = strcmp(Health(MON_TASK), "ERROR") == 0;
        if (monitorLate) mPrint("ERROR: Monitor deadline\r\n");
        /* Skip missed releases instead of bursting stale frames. */
        now = (xTaskGetTickCount() - base) / 1000U;
        missedFrames += now;
        base += now * 1000U;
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

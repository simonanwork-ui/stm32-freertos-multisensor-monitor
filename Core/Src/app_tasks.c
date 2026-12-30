#include "main.h"
#include "cmsis_os.h"
#include "app_tasks.h"
#include "sensor_state.h"
#include "alarm.h"
#include "telemetry.h"
#include "UART.h"
#include "DHT11.h"
#include "MPU6050.h"

#define DHT_STACK_WORDS 128
#define EVT_DHT11_OK          (1U << 0)
#define EVT_MPU6050_OK        (1U << 1)
#define EVT_EVALUATOR_OK      (1U << 2)
#define EVT_WARNING_OK        (1U << 3)

#define EVT_DHT11_ERROR       (1U << 4)
#define EVT_MPU6050_ERROR     (1U << 5)
#define EVT_QUEUE_ERROR       (1U << 6)

#define EVT_SYSTEM_READY      (1U << 7)
#define EVT_WARNING_ACTIVE    (1U << 8)

static EventGroupHandle_t systemEvents;

static osThreadId TaskDHT11Handle;
static osThreadId TaskMPU6050Handle;
static osThreadId TaskEvaluatorHandle;
static osThreadId TaskWarningHandle;
static osThreadId TaskMonitorHandle;
static osMailQId sensorMailHandle;
osMutexId uartTxMutexHandle;
static osSemaphoreId alarmWakeHandle;
static osThreadId TaskTelemetryHandle;

static void DHT11_data(void const * argument);
static void MPU6050_data(void const * argument);
static void SensorEvaluator(void const * argument);
static void Warning_task(void const * argument);
static void Monitor_task(void const * argument);
static void Telemetry_task(void const * argument);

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
static uint32_t resetFlags;
static volatile uint32_t mpuInitFail, mpuGyroFail, mpuAccelFail, i2cRestartFail;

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

/* Software-started STM32F1 IWDG. LSI / 128, 4000 counts.
   A single supervisor services it every 5 s only on fresh progress.
   An offline sensor still reports failed attempts and must not cause reboots. */
static void WatchdogStart(void)
{
    uint32_t start = HAL_GetTick();
    resetFlags = RCC->CSR;
    RCC->CSR |= RCC_CSR_RMVF;
    IWDG->KR = 0xCCCCU;
    IWDG->KR = 0x5555U;
    IWDG->PR = 5U;
    IWDG->RLR = 3999U;
    while (IWDG->SR != 0U) {
        Require(HAL_GetTick() - start < 100U, 32);
    }
    IWDG->KR = 0xAAAAU;
}

static uint32_t WatchdogCheck(void)
{
    static uint32_t last[TASKS];
    unsigned i;
    uint32_t stalled = 0;
    taskENTER_CRITICAL();
    for (i = 0; i < TASKS; ++i) {
        if (!progress[i].started || progress[i].tick == last[i] ||
            xTaskGetTickCount() - progress[i].tick > deadlines[i])
            stalled |= 1UL << i;
        last[i] = progress[i].tick;
    }
    taskEXIT_CRITICAL();
    if (!stalled) IWDG->KR = 0xAAAAU;
    return stalled;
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
    xEventGroupSetBits(systemEvents, EVT_QUEUE_ERROR);
}

static void ReturnBlock(SensorData_t *block)
{
    if (osMailFree(sensorMailHandle, block) != osOK) MailError(&mailFreeErrors);
}

static void SendReading(SensorType_t id, uint32_t valid, float a, float b)
{
    const EventBits_t ok = id == SENSOR_DHT11 ? EVT_DHT11_OK : EVT_MPU6050_OK;
    const EventBits_t err = id == SENSOR_DHT11 ? EVT_DHT11_ERROR : EVT_MPU6050_ERROR;
    uint32_t tick = xTaskGetTickCount();
    uint32_t seq = ++producerSeq[id];
    SensorData_t *block;
    xEventGroupClearBits(systemEvents, valid ? err : ok);
    xEventGroupSetBits(systemEvents, valid ? ok : err);
    block = osMailAlloc(sensorMailHandle, 0);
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
    if (osMailPut(sensorMailHandle, block) != osOK) {
        ReturnBlock(block);
        MailError(&mailPutErrors);
    }
}

void App_Start(void)
{
  Require(HAL_TIM_Base_Start_IT(&htim1) == HAL_OK, 23);
  Require(HAL_TIM_Base_Start_IT(&htim2) == HAL_OK, 24);
  osMutexDef(uartTxMutex);
  uartTxMutexHandle = osMutexCreate(osMutex(uartTxMutex));
  Require(uartTxMutexHandle != NULL, 10);
  osMutexDef(sensorSnapshot);
  snapshotLock = osMutexCreate(osMutex(sensorSnapshot));
  Require(snapshotLock != NULL, 11);
  osSemaphoreDef(alarmWake);
  alarmWakeHandle = osSemaphoreCreate(osSemaphore(alarmWake), 1);
  Require(alarmWakeHandle != NULL, 12);
  Require(osSemaphoreWait(alarmWakeHandle, 0) == osOK, 13);
  osMailQDef(sensorMail, 14, SensorData_t);
  sensorMailHandle = osMailCreate(osMailQ(sensorMail), NULL);
  Require(sensorMailHandle != NULL, 14);
  osThreadDef(TaskDHT11, DHT11_data, osPriorityNormal, 1, DHT_STACK_WORDS);
  TaskDHT11Handle = osThreadCreate(osThread(TaskDHT11), NULL);
  Require(TaskDHT11Handle != NULL, 15);
  osThreadDef(TaskMPU6050, MPU6050_data, osPriorityHigh, 1, 128);
  TaskMPU6050Handle = osThreadCreate(osThread(TaskMPU6050), NULL);
  Require(TaskMPU6050Handle != NULL, 16);
  osThreadDef(TaskEvaluator, SensorEvaluator, osPriorityAboveNormal, 1, 258);
  TaskEvaluatorHandle = osThreadCreate(osThread(TaskEvaluator), NULL);
  Require(TaskEvaluatorHandle != NULL, 17);
  osThreadDef(TaskWarning, Warning_task, osPriorityRealtime, 1, 128);
  TaskWarningHandle = osThreadCreate(osThread(TaskWarning), NULL);
  Require(TaskWarningHandle != NULL, 18);
  osThreadDef(TaskMonitor, Monitor_task, osPriorityNormal, 1, 256);
  TaskMonitorHandle = osThreadCreate(osThread(TaskMonitor), NULL);
  Require(TaskMonitorHandle != NULL, 19);
  osThreadDef(TaskTelemetry, Telemetry_task, osPriorityNormal, 1, 256);
  TaskTelemetryHandle = osThreadCreate(osThread(TaskTelemetry), NULL);
  Require(TaskTelemetryHandle != NULL, 20);
  systemEvents = xEventGroupCreate();
  Require(systemEvents != NULL, 21);
  WatchdogStart();
  osKernelStart();
  Require(0, 22);
}

/* Only the pulse readout suspends scheduling. IRQs remain enabled. */
static void DHT11_data(void const * argument)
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

static void MPU6050_data(void const * argument)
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
                    ++i2cRestartFail;
                    SendReading(SENSOR_MPU6050, 0, 0, 0);
                    osDelay(1000);
                    continue;
                }
            }
            online = MPU6050_Init();
            if (!online) ++mpuInitFail;
            if (online)
            {
                osDelay(100);
                continue;
            }
        }

        if (online && !MPU6050_ReadG()) {
            ++mpuGyroFail;
            online = 0;
        } else if (online && !MPU6050_ReadA()) {
            ++mpuAccelFail;
            online = 0;
        }
        if (online)
        {
            /* Unsigned subtraction also covers the 32-bit RTOS tick wrap. */
            uint32_t tick = xTaskGetTickCount();
            uint32_t elapsed = haveSample ? (tick - lastSample) * portTICK_PERIOD_MS : 0U;
            MPU6050_ApplyCalibration();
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

/* Single writer of the published snapshot and active alarm reasons. */
static void SensorEvaluator(void const *argument)
{
    Snapshot current = {0};
    uint32_t wasReady = 0;
    xEventGroupSetBits(systemEvents, EVT_EVALUATOR_OK);
    for (;;) {
        osEvent ev = osMailGet(sensorMailHandle, 10);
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
            if (osSemaphoreRelease(alarmWakeHandle) != osOK) ++alarmMerged;
        }
        if (previous != current.reason) {
            if (current.reason) xEventGroupSetBits(systemEvents, EVT_WARNING_ACTIVE);
            else xEventGroupClearBits(systemEvents, EVT_WARNING_ACTIVE);
        }
        ready = current.source[0].valid && current.source[1].valid &&
                (xEventGroupGetBits(systemEvents) & EVT_WARNING_OK);
        if (ready != wasReady) {
            if (ready) xEventGroupSetBits(systemEvents, EVT_SYSTEM_READY);
            else xEventGroupClearBits(systemEvents, EVT_SYSTEM_READY);
            wasReady = ready;
        }
        CopySnapshot(&published, &current);
    }
}
static void Warning_task(void const *argument)
{
    Alarm_Set(0);
    xEventGroupSetBits(systemEvents, EVT_WARNING_OK);
    for (;;) {
        unsigned i;
        Beat(ALERT_TASK);
        if (osSemaphoreWait(alarmWakeHandle, 1000) != osOK) continue;
        for (i = 0; i < 10; ++i) {
            Beat(ALERT_TASK);
            Alarm_Set(1);
            osDelay(100);
            Alarm_Set(0);
            osDelay(100);
        }
    }
}

static void Monitor_task(void const *argument)
{
    static Snapshot diagnostic;
    TickType_t base = xTaskGetTickCount();
    for (;;) {
        uint32_t now;
        uint32_t stalled;
        vTaskDelayUntil(&base, 5000);
        Beat(MON_TASK);
        stalled = WatchdogCheck();
        CopySnapshot(&diagnostic, &published);
        now = xTaskGetTickCount();
        Expire(&diagnostic, now);
        mPrint("\r\n===== RTOS MONITOR =====\r\n");
        mPrint("Tick: %lu ms\r\n", (unsigned long)now);
        mPrint("Heap free: %lu bytes\r\n", (unsigned long)xPortGetFreeHeapSize());
        mPrint("P0 words=%u log=0 minHeap=%lu telemetry=%lu\r\n",
               (unsigned)DHT_STACK_WORDS, (unsigned long)xPortGetMinimumEverFreeHeapSize(),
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
        mPrint("Watchdog reset=%u flags=%08lX stalled=%lu events=%lu\r\n",
               (unsigned)((resetFlags & RCC_CSR_IWDGRSTF) != 0U), (unsigned long)resetFlags,
               (unsigned long)stalled, (unsigned long)xEventGroupGetBits(systemEvents));
        mPrint("IMU initFail=%lu gyroFail=%lu accelFail=%lu restartFail=%lu\r\n",
               (unsigned long)mpuInitFail, (unsigned long)mpuGyroFail,
               (unsigned long)mpuAccelFail, (unsigned long)i2cRestartFail);
        mPrint("Mail allocFail=%lu putFail=%lu freeFail=%lu semFail=%lu\r\n",
               (unsigned long)mailAllocErrors, (unsigned long)mailPutErrors,
               (unsigned long)mailFreeErrors, (unsigned long)alarmMerged);
        mPrint("TX lock=%lu length=%lu timeout=%lu error=%lu skipped=%lu\r\n",
               (unsigned long)txLockFail, (unsigned long)txLengthFail, (unsigned long)txTimeout,
               (unsigned long)txFail, (unsigned long)missedFrames);
        mPrint("========================\r\n");
    }
}

static void Telemetry_task(void const *argument)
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
        Telemetry_Send(&frame, now);
        monitorLate = strcmp(Health(MON_TASK), "ERROR") == 0;
        if (monitorLate) mPrint("ERROR: Monitor deadline\r\n");
        /* Skip missed releases instead of bursting stale frames. */
        now = (xTaskGetTickCount() - base) / 1000U;
        missedFrames += now;
        base += now * 1000U;
    }
}

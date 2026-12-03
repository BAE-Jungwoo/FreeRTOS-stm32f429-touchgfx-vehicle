/*
 * PC 동작 비교 시험용 가짜 RTOS 환경.
 * 실제 Core/Src/main.c를 PC에서 컴파일해 이 파일과 링크한다.
 * 태스크 함수를 시드로 만든 같은 입력으로 실행하고, 바깥에서 보이는 결과
 * (GPIO, 큐 출력, 상태 신호, 타이머, 로그)를 한 줄씩 표준 출력에 기록한다.
 * 수정 전/후 main.c로 만든 두 실행 파일의 기록을 비교해 동작이 같은지 확인한다.
 */
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "main.h"
#include "cmsis_os.h"
#include "queue.h"
#include "gui/common/AppConfig.h"

/* main.c의 전역 객체 */
extern osMessageQueueId_t sensorQueueHandle, commandQueueHandle, stateQueueHandle,
                          logQueueHandle, warningQueueHandle;
extern osTimerId_t turnCancelTimerHandle;
extern osMutexId_t statsMutexHandle;
extern osSemaphoreId_t adcSemHandle;
extern osEventFlagsId_t healthEventHandle;
extern volatile uint16_t adcBuf[2];

void StartSensorTask(void *argument);
void StartControlTask(void *argument);
void StartWarningTask(void *argument);
void StartHealthTask(void *argument);
void TurnCancelTimerCallback(void *argument);

/* ---------------------------------------------------------------- 공용 */
static jmp_buf exitTask;
static uint32_t now;
static uint32_t endTick;
static uint64_t rng;

static uint32_t Rand(uint32_t n)
{
  rng = rng * 6364136223846793005ULL + 1442695040888963407ULL;
  return (uint32_t)(rng >> 33) % n;
}

#define REC(...) do { printf("%6lu ", (unsigned long)now); printf(__VA_ARGS__); printf("\n"); } while (0)

/* main.c의 Error_Handler 안 __disable_irq()를 시험 빌드에서 이 함수로 바꾼다. */
void harness_error_handler(void)
{
  REC("ERROR_HANDLER");
  longjmp(exitTask, 1);
}

/* ---------------------------------------------------------------- 큐 */
typedef struct
{
  const char* name;
  size_t size;
  uint32_t cap;
  uint32_t count;
  uint32_t head;
  uint8_t buf[16][sizeof(AppState) > 64 ? sizeof(AppState) : 64];
} FakeQueue;

static FakeQueue qSensor  = { "sensorQ",  sizeof(SensorData), 1 };
static FakeQueue qCommand = { "commandQ", sizeof(AppCommand), 16 };
static FakeQueue qState   = { "stateQ",   sizeof(AppState),   1 };
static FakeQueue qLog     = { "logQ",     sizeof(LogMsg),     16 };
static FakeQueue qWarning = { "warningQ", sizeof(AppState),   1 };

static void RecordWrite(FakeQueue* q, const void* item)
{
  if (q == &qLog)
  {
    const LogMsg* m = (const LogMsg*)item;
    char text[sizeof(m->text) + 1];
    memcpy(text, m->text, sizeof(m->text));
    text[sizeof(m->text)] = '\0';
    size_t n = strlen(text);
    if (n > 0 && text[n - 1] == '\n') text[n - 1] = '\0';
    REC("LOG \"%s\"", text);
  }
  else if (q == &qSensor)
  {
    const SensorData* d = (const SensorData*)item;
    REC("WRITE %s amb=%ld pot=%ld spd=%ld rpm=%ld", q->name, (long)d->ambientRaw,
        (long)d->potRaw, (long)d->speedKmh, (long)d->rpmPercent);
  }
  else if (q == &qState || q == &qWarning)
  {
    const AppState* s = (const AppState*)item;
    REC("WRITE %s amb=%ld pot=%ld spd=%ld rpm=%ld mode=%u head=%u turn=%u blink=%u over=%u",
        q->name, (long)s->ambientRaw, (long)s->potRaw, (long)s->speedKmh, (long)s->rpmPercent,
        s->headlightMode, s->headlightOn, s->turnSignal, s->blinkOn, s->overspeedWarning);
  }
  else if (q == &qCommand)
  {
    REC("WRITE %s cmd=%u", q->name, (unsigned)*(const AppCommand*)item);
  }
}

static int QueuePush(FakeQueue* q, const void* item)
{
  if (q == &qLog)
  {
    /* 로그는 LoggerTask가 바로 꺼내 간다고 보고 기록만 한다. */
    RecordWrite(q, item);
    return 1;
  }
  if (q->count >= q->cap) return 0;
  memcpy(q->buf[(q->head + q->count) % q->cap], item, q->size);
  q->count++;
  RecordWrite(q, item);
  return 1;
}

static int QueuePop(FakeQueue* q, void* item)
{
  if (q->count == 0) return 0;
  if (item != NULL) memcpy(item, q->buf[q->head], q->size);
  q->head = (q->head + 1) % q->cap;
  q->count--;
  return 1;
}

/* ---------------------------------------------------------------- 시나리오 */
typedef enum { MODE_CONTROL, MODE_WARNING, MODE_HEALTH, MODE_SENSOR } Mode;
static Mode mode;

/* 제어 태스크 입력: 명령 도착 시각, 센서 값 도착 시각 */
#define MAX_EVENTS 8192
typedef struct { uint32_t t; AppCommand cmd; } CmdEvent;
typedef struct { uint32_t t; SensorData d; } SensorEvent;
static CmdEvent cmdEvents[MAX_EVENTS];
static uint32_t cmdCount, cmdNext;
static SensorEvent sensorEvents[MAX_EVENTS];
static uint32_t sensorCount, sensorNext;

/* 소프트웨어 타이머(방향지시등 자동 해제) */
static int timerArmed;
static uint32_t timerExpiry;
static uint32_t timerFailPercent;

/* 경고 태스크 입력 */
static AppState warningInputs[MAX_EVENTS];
static uint32_t warningCount, warningNext;

/* 상태 감시 태스크 입력 */
static uint32_t healthWaits, healthWaitLimit;

/* 센서 태스크 입력 */
static int dmaStarted;

static void BuildControlScenario(void)
{
  uint32_t t = 0;
  while (cmdCount < MAX_EVENTS && t < endTick)
  {
    /* 간격: 같은 시각(몰림), 짧은 간격, 5초 자동 해제가 일어날 만큼 긴 공백 */
    uint32_t g = Rand(100);
    t += (g < 10) ? 0 : (g < 85) ? 1 + Rand(600) : 3000 + Rand(6000);
    if (Rand(100) < 2)
    {
      /* 명령 20개가 한꺼번에 몰려 길이 16 명령 큐가 가득 차는 경우 */
      for (int k = 0; k < 20 && cmdCount < MAX_EVENTS; k++)
      {
        cmdEvents[cmdCount].t = t;
        cmdEvents[cmdCount].cmd = (AppCommand)Rand(4); /* 취소 명령은 GUI가 보내지 않는다 */
        cmdCount++;
      }
      continue;
    }
    /* GUI가 보내는 명령만 넣는다. APP_CMD_TURN_CANCEL은 실제로도 자동 해제 타이머만 보낸다. */
    uint32_t r = Rand(100);
    AppCommand c = (r < 15) ? APP_CMD_HEADLIGHT_CYCLE
                 : (r < 45) ? APP_CMD_TURN_LEFT
                 : (r < 75) ? APP_CMD_TURN_RIGHT
                 :            APP_CMD_HAZARD_TOGGLE;
    cmdEvents[cmdCount].t = t;
    cmdEvents[cmdCount].cmd = c;
    cmdCount++;
  }

  int32_t amb = 3300, pot = 2000;
  for (t = 20; t < endTick && sensorCount < MAX_EVENTS; t += 20)
  {
    if (Rand(100) < 5) continue; /* 센서 값이 안 오는 구간(20 tick 대기 시간 초과 경로) */
    amb += (int32_t)Rand(161) - 80;
    if (amb < 2800) amb = 2800;
    if (amb > 3800) amb = 3800;
    pot += (int32_t)Rand(401) - 200;
    if (pot < 0) pot = 0;
    if (pot > 4095) pot = 4095;
    SensorEvent* e = &sensorEvents[sensorCount++];
    e->t = t;
    e->d.ambientRaw = amb;
    e->d.potRaw = pot;
    e->d.speedKmh = (pot * APP_MAX_SPEED_KMH) / APP_ADC_MAX_VALUE;
    e->d.rpmPercent = (pot * 100) / APP_ADC_MAX_VALUE;
  }
}

/* 고정 시나리오. 좌측을 켜고 5초 자동 해제 직전에 우측을 누른다(stale),
   또는 좌측만 켜고 자동 해제를 기다린다(normal). 센서 값은 20 tick마다 일정하게 들어온다. */
static void BuildFixedScenario(int stale)
{
  cmdEvents[cmdCount].t = 100;
  cmdEvents[cmdCount].cmd = APP_CMD_TURN_LEFT;
  cmdCount++;
  if (stale)
  {
    /* 우측 명령이 타이머 만료(5100)보다 먼저 큐에 들어가고, 제어 태스크는 둘을 같은 반복에서 처리한다. */
    cmdEvents[cmdCount].t = 5095;
    cmdEvents[cmdCount].cmd = APP_CMD_TURN_RIGHT;
    cmdCount++;
  }
  for (uint32_t t = 20; t < endTick; t += 20)
  {
    SensorEvent* e = &sensorEvents[sensorCount++];
    e->t = t;
    e->d.ambientRaw = 3700;
    e->d.potRaw = 1500;
    e->d.speedKmh = (1500 * APP_MAX_SPEED_KMH) / APP_ADC_MAX_VALUE;
    e->d.rpmPercent = (1500 * 100) / APP_ADC_MAX_VALUE;
  }
}

/* 시각 to까지 일어나는 일(명령 도착, 타이머 만료)을 시간 순서대로 처리한다. */
static void AdvanceTo(uint32_t to)
{
  for (;;)
  {
    uint32_t tCmd = (cmdNext < cmdCount) ? cmdEvents[cmdNext].t : UINT32_MAX;
    uint32_t tTimer = timerArmed ? timerExpiry : UINT32_MAX;
    uint32_t t = (tTimer <= tCmd) ? tTimer : tCmd;
    if (t > to) break;
    now = (t > now) ? t : now;
    if (now > endTick) longjmp(exitTask, 1);
    if (tTimer <= tCmd)
    {
      timerArmed = 0;
      REC("TIMER_EXPIRE");
      TurnCancelTimerCallback(NULL);
    }
    else
    {
      AppCommand c = cmdEvents[cmdNext++].cmd;
      uint8_t ok = App_PostCommand(c);
      REC("GUI_POST cmd=%u ok=%u", (unsigned)c, ok);
    }
  }
  now = (to > now) ? to : now;
  if (now > endTick) longjmp(exitTask, 1);
}

/* ---------------------------------------------------------------- CMSIS-RTOS2 가짜 구현 */
uint32_t osKernelGetTickCount(void) { return now; }
uint32_t osKernelGetTickFreq(void) { return 1000U; }

static FakeQueue* Q(osMessageQueueId_t id) { return (FakeQueue*)id; }

osStatus_t osMessageQueuePut(osMessageQueueId_t mq_id, const void* msg_ptr, uint8_t msg_prio, uint32_t timeout)
{
  (void)msg_prio;
  (void)timeout;
  return QueuePush(Q(mq_id), msg_ptr) ? osOK : osErrorResource;
}

osStatus_t osMessageQueueGet(osMessageQueueId_t mq_id, void* msg_ptr, uint8_t* msg_prio, uint32_t timeout)
{
  FakeQueue* q = Q(mq_id);
  (void)msg_prio;

  if (mode == MODE_CONTROL && q == &qSensor)
  {
    /* 이미 도착한 값이 여럿이면 길이 1 큐 특성상 마지막 값만 남는다. */
    int have = 0;
    SensorData d;
    while (sensorNext < sensorCount && sensorEvents[sensorNext].t <= now)
    {
      d = sensorEvents[sensorNext++].d;
      have = 1;
    }
    if (!have && sensorNext < sensorCount && sensorEvents[sensorNext].t <= now + timeout)
    {
      AdvanceTo(sensorEvents[sensorNext].t);
      d = sensorEvents[sensorNext++].d;
      have = 1;
    }
    if (have)
    {
      memcpy(msg_ptr, &d, sizeof(d));
      return osOK;
    }
    AdvanceTo(now + timeout);
    return osErrorTimeout;
  }

  if (mode == MODE_WARNING && q == &qWarning)
  {
    if (warningNext >= warningCount) longjmp(exitTask, 1);
    now += 1 + Rand(30);
    memcpy(msg_ptr, &warningInputs[warningNext++], sizeof(AppState));
    return osOK;
  }

  /* 그 밖의 경우(최신값 덮어쓰기 과정의 꺼내기, 명령 큐 읽기)는 실제 큐 동작 */
  return QueuePop(q, msg_ptr) ? osOK : osErrorResource;
}

/* xQueueOverwrite()가 부르는 함수. 길이 1 큐를 덮어쓴다. */
BaseType_t xQueueGenericSend(QueueHandle_t xQueue, const void* const pvItemToQueue,
                             TickType_t xTicksToWait, const BaseType_t xCopyPosition)
{
  FakeQueue* q = (FakeQueue*)xQueue;
  (void)xTicksToWait;
  if (xCopyPosition == queueOVERWRITE)
  {
    if (q->cap != 1)
    {
      REC("ASSERT_FAIL overwrite on length %lu queue", (unsigned long)q->cap);
      longjmp(exitTask, 1);
    }
    q->count = 0;
    q->head = 0;
  }
  return QueuePush(q, pvItemToQueue) ? pdPASS : errQUEUE_FULL;
}

osStatus_t osTimerStart(osTimerId_t timer_id, uint32_t ticks)
{
  (void)timer_id;
  if (Rand(100) < timerFailPercent)
  {
    REC("TIMER_START ticks=%lu FAIL", (unsigned long)ticks);
    return osError;
  }
  timerArmed = 1;
  timerExpiry = now + ticks;
  REC("TIMER_START ticks=%lu", (unsigned long)ticks);
  return osOK;
}

osStatus_t osTimerStop(osTimerId_t timer_id)
{
  (void)timer_id;
  int wasArmed = timerArmed;
  timerArmed = 0;
  REC("TIMER_STOP armed=%d", wasArmed);
  return wasArmed ? osOK : osErrorResource;
}

uint32_t osEventFlagsSet(osEventFlagsId_t ef_id, uint32_t flags)
{
  (void)ef_id;
  REC("FLAG_SET 0x%02lx", (unsigned long)flags);
  return flags;
}

uint32_t osEventFlagsClear(osEventFlagsId_t ef_id, uint32_t flags)
{
  (void)ef_id;
  REC("FLAG_CLEAR 0x%02lx", (unsigned long)flags);
  return 0U;
}

uint32_t osEventFlagsGet(osEventFlagsId_t ef_id)
{
  (void)ef_id;
  uint32_t r = Rand(10);
  uint32_t v = (r == 0) ? osFlagsErrorTimeout : Rand(16);
  REC("FLAG_GET -> 0x%08lx", (unsigned long)v);
  return v;
}

uint32_t osEventFlagsWait(osEventFlagsId_t ef_id, uint32_t flags, uint32_t options, uint32_t timeout)
{
  (void)ef_id;
  if (healthWaits++ >= healthWaitLimit) longjmp(exitTask, 1);
  uint32_t r = Rand(100);
  uint32_t v;
  if (r < 60)       { v = flags; now += 1 + Rand(timeout); }           /* 세 신호 모두 도착 */
  else if (r < 80)  { v = osFlagsErrorTimeout; now += timeout; }       /* 시간 초과 */
  else if (r < 90)  { v = flags | (1U << (3 + Rand(4))); now += 1 + Rand(timeout); } /* 다른 비트도 섞임 */
  else if (r < 95)  { v = Rand(8); now += 1 + Rand(timeout); }         /* 일부 신호만 */
  else
  {
    /* 다른 오류 코드. osFlagsErrorUnknown은 하위 세 비트가 모두 1이라 오류 비트 확인이 꼭 필요하다. */
    static const uint32_t errors[] = { osFlagsErrorUnknown, osFlagsErrorResource,
                                       osFlagsErrorParameter, osFlagsErrorISR };
    v = errors[Rand(4)];
    now += timeout;
  }
  REC("FLAG_WAIT flags=0x%02lx opt=%lu timeout=%lu -> 0x%08lx", (unsigned long)flags,
      (unsigned long)options, (unsigned long)timeout, (unsigned long)v);
  return v;
}

osStatus_t osMutexAcquire(osMutexId_t mutex_id, uint32_t timeout)
{
  (void)mutex_id;
  (void)timeout;
  return (Rand(20) == 0) ? osErrorTimeout : osOK;
}

osStatus_t osMutexRelease(osMutexId_t mutex_id) { (void)mutex_id; return osOK; }

osStatus_t osSemaphoreAcquire(osSemaphoreId_t semaphore_id, uint32_t timeout)
{
  (void)semaphore_id;
  if (timeout == 0U) return osErrorResource;
  if (dmaStarted && Rand(50) != 0)
  {
    now += 1;
    return osOK;
  }
  now += timeout;
  REC("ADC_WAIT_TIMEOUT");
  return osErrorTimeout;
}

osStatus_t osDelayUntil(uint32_t ticks)
{
  REC("DELAY_UNTIL %lu", (unsigned long)ticks);
  if (ticks > now) now = ticks;
  if (now > endTick) longjmp(exitTask, 1);
  return osOK;
}

/* ---------------------------------------------------------------- HAL 가짜 구현 */
void HAL_GPIO_WritePin(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin, GPIO_PinState PinState)
{
  const char* name = (GPIO_Pin == HeadLight_Pin) ? "HEAD"
                   : (GPIO_Pin == TurnLeft_Pin)  ? "LEFT"
                   : (GPIO_Pin == TurnRight_Pin) ? "RIGHT" : "OTHER";
  (void)GPIOx;
  REC("GPIO %s=%d", name, (int)PinState);
}

HAL_StatusTypeDef HAL_IWDG_Refresh(IWDG_HandleTypeDef* hiwdg)
{
  (void)hiwdg;
  if (Rand(3000) == 0)
  {
    REC("IWDG_REFRESH -> ERROR");
    return HAL_ERROR;
  }
  REC("IWDG_REFRESH");
  return HAL_OK;
}

HAL_StatusTypeDef HAL_ADC_Start_DMA(ADC_HandleTypeDef* hadc, uint32_t* pData, uint32_t Length)
{
  (void)hadc;
  (void)pData;
  (void)Length;
  if (Rand(40) == 0)
  {
    dmaStarted = 0;
    REC("ADC_START -> ERROR");
    return HAL_ERROR;
  }
  adcBuf[0] = (uint16_t)Rand(4096);
  adcBuf[1] = (uint16_t)Rand(4096);
  dmaStarted = 1;
  return HAL_OK;
}

HAL_StatusTypeDef HAL_ADC_Stop_DMA(ADC_HandleTypeDef* hadc)
{
  (void)hadc;
  dmaStarted = 0;
  return HAL_OK;
}

/* ---------------------------------------------------------------- 실행 */
int main(int argc, char** argv)
{
  if (argc < 3)
  {
    fprintf(stderr, "usage: %s control|stale|normal|warning|health|sensor seed\n", argv[0]);
    return 2;
  }
  rng = strtoull(argv[2], NULL, 10) * 2654435761ULL + 1ULL;
  setvbuf(stdout, NULL, _IOFBF, 1 << 16);

  sensorQueueHandle  = (osMessageQueueId_t)&qSensor;
  commandQueueHandle = (osMessageQueueId_t)&qCommand;
  stateQueueHandle   = (osMessageQueueId_t)&qState;
  logQueueHandle     = (osMessageQueueId_t)&qLog;
  warningQueueHandle = (osMessageQueueId_t)&qWarning;
  turnCancelTimerHandle = (osTimerId_t)&timerArmed;
  statsMutexHandle   = (osMutexId_t)&rng;
  adcSemHandle       = (osSemaphoreId_t)&dmaStarted;
  healthEventHandle  = (osEventFlagsId_t)&healthWaits;

  if (strcmp(argv[1], "control") == 0)
  {
    mode = MODE_CONTROL;
    endTick = 120000U;
    timerFailPercent = 10;
    BuildControlScenario();
    if (setjmp(exitTask) == 0) StartControlTask(NULL);
  }
  else if (strcmp(argv[1], "stale") == 0 || strcmp(argv[1], "normal") == 0)
  {
    mode = MODE_CONTROL;
    endTick = 12000U;
    timerFailPercent = 0;
    BuildFixedScenario(strcmp(argv[1], "stale") == 0);
    if (setjmp(exitTask) == 0) StartControlTask(NULL);
  }
  else if (strcmp(argv[1], "warning") == 0)
  {
    mode = MODE_WARNING;
    endTick = UINT32_MAX;
    int32_t spd = 100;
    for (warningCount = 0; warningCount < 6000; warningCount++)
    {
      AppState* s = &warningInputs[warningCount];
      memset(s, 0, sizeof(*s));
      spd += (int32_t)Rand(9) - 4;
      if (Rand(200) == 0) spd = (int32_t)Rand(181);
      if (spd < 0) spd = 0;
      if (spd > 180) spd = 180;
      s->speedKmh = spd;
      s->ambientRaw = (int32_t)Rand(4096);
      s->potRaw = (int32_t)Rand(4096);
      s->rpmPercent = (int32_t)Rand(101);
      s->headlightMode = (uint8_t)Rand(3);
      s->headlightOn = (uint8_t)Rand(2);
      s->turnSignal = (uint8_t)Rand(4);
      s->blinkOn = (uint8_t)Rand(2);
      s->overspeedWarning = (uint8_t)Rand(2); /* 입력값은 덮어써져야 한다 */
    }
    if (setjmp(exitTask) == 0) StartWarningTask(NULL);
  }
  else if (strcmp(argv[1], "health") == 0)
  {
    mode = MODE_HEALTH;
    endTick = UINT32_MAX;
    healthWaitLimit = 4000;
    if (setjmp(exitTask) == 0) StartHealthTask(NULL);
  }
  else if (strcmp(argv[1], "sensor") == 0)
  {
    mode = MODE_SENSOR;
    endTick = 60000U;
    if (setjmp(exitTask) == 0) StartSensorTask(NULL);
  }
  else
  {
    fprintf(stderr, "unknown mode\n");
    return 2;
  }

  REC("END");
  fflush(stdout);
  return 0;
}

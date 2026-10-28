#ifndef SCHEDULER_H
#define SCHEDULER_H
#include <stdint.h>
typedef enum { SCHED_INPUT_5MS, SCHED_MONITOR_10MS, SCHED_DISPLAY_100MS, SCHED_TASK_COUNT } SchedulerTask;
typedef void (*SchedulerCallback)(void);
typedef struct {
  uint32_t period_ms;
  uint32_t last_release_ms;
  volatile uint32_t runs;
  volatile uint32_t skipped;
  volatile uint32_t max_lateness_ms;
  SchedulerCallback callback;
} SchedulerTaskState;
extern volatile uint32_t scheduler_ms;
extern SchedulerTaskState scheduler_tasks[SCHED_TASK_COUNT];
/* Init/register before starting TIM6. Run only from main; callbacks must not block. */
void Scheduler_Init(void);
void Scheduler_Register(SchedulerTask task, SchedulerCallback callback);
void Scheduler_TickISR(void);
uint32_t Scheduler_NowMs(void);
void Scheduler_Run(void);
#endif

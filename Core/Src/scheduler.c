#include "scheduler.h"
#include <stddef.h>

volatile uint32_t scheduler_ms;
SchedulerTaskState scheduler_tasks[SCHED_TASK_COUNT];

void Scheduler_Init(void)
{
  static const uint32_t periods[SCHED_TASK_COUNT] = {5, 10, 100};
  scheduler_ms = 0;
  for (uint32_t i = 0; i < SCHED_TASK_COUNT; i++)
  {
    scheduler_tasks[i] = (SchedulerTaskState){0};
    scheduler_tasks[i].period_ms = periods[i];
  }
}
void Scheduler_Register(SchedulerTask task, SchedulerCallback callback)
{
  if ((uint32_t)task < SCHED_TASK_COUNT)
    scheduler_tasks[task].callback = callback;
}
void Scheduler_TickISR(void) { scheduler_ms++; }
uint32_t Scheduler_NowMs(void) { return scheduler_ms; }

void Scheduler_Run(void)
{
  for (uint32_t i = 0; i < SCHED_TASK_COUNT; i++)
  {
    SchedulerTaskState *task = &scheduler_tasks[i];
    uint32_t elapsed = Scheduler_NowMs() - task->last_release_ms;
    if (elapsed >= task->period_ms)
    {
      uint32_t releases = elapsed / task->period_ms;
      uint32_t lateness = elapsed - task->period_ms;
      /* Preserve phase, skip missed releases instead of replaying stale work. */
      task->last_release_ms += releases * task->period_ms;
      if (task->callback != NULL)
      {
        task->skipped += releases - 1;
        if (lateness > task->max_lateness_ms) task->max_lateness_ms = lateness;
        task->runs++;
        task->callback();
      }
    }
  }
}

#ifndef CAN_TEST_H
#define CAN_TEST_H
#include "main.h"
#define CAN_RX_SLOT_COUNT 16U
#define CAN_RX_LOG_COUNT 32U
typedef struct {
  uint32_t valid, id, extended, length;
  uint8_t data[8];
  uint32_t count, last_ms, period_ms, age_ms;
} CanRxSlot;
typedef struct {
  uint32_t sequence, tick_ms, id, extended, length;
  uint8_t data[8];
} CanRxLog;
extern volatile CanRxSlot can_rx_slots[CAN_RX_SLOT_COUNT];
extern volatile CanRxLog can_rx_log[CAN_RX_LOG_COUNT];
extern volatile uint32_t can_rx_slot_count, can_rx_slot_overflow, can_rx_log_next;
void CAN_Test_Init(void);
void CAN_Test_Poll(void);
#endif

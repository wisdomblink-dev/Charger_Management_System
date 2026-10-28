#include "can_test.h"
#include "fdcan.h"
#include "scheduler.h"
#include "charger.h"

volatile uint32_t can_ready, can_init_step, can_hal_error;
/* Receive-only observer: no application frames are transmitted. Normal mode ACKs. */
volatile CanRxSlot can_rx_slots[CAN_RX_SLOT_COUNT];
volatile CanRxLog can_rx_log[CAN_RX_LOG_COUNT];
volatile uint32_t can_rx_slot_count, can_rx_slot_overflow, can_rx_log_next;
volatile uint32_t can_rx_count, can_rx_id, can_rx_length, can_rx_extended;
volatile uint8_t can_rx_data[8];
volatile uint32_t can_rx_tick, can_rx_api_errors, can_rx_fifo_lost;
volatile uint32_t can_bus_off, can_error_passive, can_last_error;
volatile uint32_t can_tx_error_count, can_rx_error_count;
static uint32_t last_status;

static void CAN_RecordRx(const FDCAN_RxHeaderTypeDef *rx,
                         const uint8_t *data, uint32_t now)
{
  uint32_t extended = (rx->IdType == FDCAN_EXTENDED_ID);
  uint32_t length = (rx->DataLength <= 8) ? rx->DataLength : 8;
  uint32_t slot = CAN_RX_SLOT_COUNT;
  for (uint32_t i = 0; i < can_rx_slot_count; i++)
  {
    if (can_rx_slots[i].id == rx->Identifier &&
        can_rx_slots[i].extended == extended) { slot = i; break; }
  }
  if (slot == CAN_RX_SLOT_COUNT && can_rx_slot_count < CAN_RX_SLOT_COUNT)
    slot = can_rx_slot_count++;
  if (slot < CAN_RX_SLOT_COUNT)
  {
    volatile CanRxSlot *entry = &can_rx_slots[slot];
    entry->valid = 0;
    entry->period_ms = entry->count ? now - entry->last_ms : 0;
    entry->id = rx->Identifier;
    entry->extended = extended;
    entry->length = rx->DataLength;
    for (uint32_t i = 0; i < 8; i++) entry->data[i] = i < length ? data[i] : 0;
    entry->last_ms = now;
    entry->age_ms = 0;
    entry->count++;
    entry->valid = 1;
  }
  else can_rx_slot_overflow++;

  volatile CanRxLog *log = &can_rx_log[can_rx_log_next];
  log->sequence = 0; /* Zero means empty or currently being written. */
  log->tick_ms = now;
  log->id = rx->Identifier;
  log->extended = extended;
  log->length = rx->DataLength;
  for (uint32_t i = 0; i < 8; i++) log->data[i] = i < length ? data[i] : 0;
  log->sequence = can_rx_count + 1;
  can_rx_log_next = (can_rx_log_next + 1) % CAN_RX_LOG_COUNT;
}

void CAN_Test_Init(void)
{
  Charger_Init();
  can_init_step = charger.can.init_step = 1;
  if (HAL_FDCAN_ConfigGlobalFilter(&hfdcan1, FDCAN_ACCEPT_IN_RX_FIFO0,
      FDCAN_ACCEPT_IN_RX_FIFO0, FDCAN_REJECT_REMOTE, FDCAN_REJECT_REMOTE) != HAL_OK)
    return;
  can_init_step = charger.can.init_step = 2;
  if (HAL_FDCAN_Start(&hfdcan1) != HAL_OK) return;
  can_init_step = charger.can.init_step = 3;
  can_ready = charger.can.ready = 1;
}

void CAN_Test_Poll(void)
{
  uint32_t now = Scheduler_NowMs();
  FDCAN_RxHeaderTypeDef rx;
  uint8_t data[64];
  if (!can_ready) { can_hal_error = HAL_FDCAN_GetError(&hfdcan1); charger.can.hal_error = can_hal_error; return; }
  for (uint32_t n = 0; n < 3 &&
       HAL_FDCAN_GetRxFifoFillLevel(&hfdcan1, FDCAN_RX_FIFO0); n++)
  {
    if (HAL_FDCAN_GetRxMessage(&hfdcan1, FDCAN_RX_FIFO0, &rx, data) != HAL_OK)
    { can_rx_api_errors++; break; }
    can_rx_id = rx.Identifier;
    can_rx_extended = (rx.IdType == FDCAN_EXTENDED_ID);
    /* Local G4 HAL v1.6.3 uses unshifted DLC values. Classic CAN: 0..8. */
    can_rx_length = rx.DataLength;
    for (uint32_t i = 0; i < 8; i++)
      can_rx_data[i] = (i < rx.DataLength) ? data[i] : 0;
    can_rx_tick = now;
    Charger_OnFrame(rx.Identifier, rx.IdType == FDCAN_EXTENDED_ID,
                    rx.RxFrameType != FDCAN_DATA_FRAME, rx.FDFormat != FDCAN_CLASSIC_CAN,
                    rx.DataLength, data, now);
    CAN_RecordRx(&rx, data, now);
    can_rx_count++;
  }
  if ((uint32_t)(now - last_status) >= 100)
  {
    FDCAN_ProtocolStatusTypeDef status = {0};
    FDCAN_ErrorCountersTypeDef errors = {0};
    last_status = now;
    for (uint32_t i = 0; i < can_rx_slot_count; i++)
      can_rx_slots[i].age_ms = now - can_rx_slots[i].last_ms;
    if (HAL_FDCAN_GetProtocolStatus(&hfdcan1, &status) == HAL_OK)
    {
      can_bus_off = status.BusOff;
      can_error_passive = status.ErrorPassive;
      if (status.LastErrorCode != 7) can_last_error = status.LastErrorCode;
    }
    if (HAL_FDCAN_GetErrorCounters(&hfdcan1, &errors) == HAL_OK)
    {
      can_tx_error_count = errors.TxErrorCnt;
      can_rx_error_count = errors.RxErrorCnt;
    }
    if (__HAL_FDCAN_GET_FLAG(&hfdcan1, FDCAN_FLAG_RX_FIFO0_MESSAGE_LOST))
    {
      can_rx_fifo_lost++;
      __HAL_FDCAN_CLEAR_FLAG(&hfdcan1, FDCAN_FLAG_RX_FIFO0_MESSAGE_LOST);
    }
    can_hal_error = HAL_FDCAN_GetError(&hfdcan1);
    if (can_bus_off && !charger.can.bus_off) charger.can.bus_off_count++;
    charger.can.bus_off = can_bus_off;
    charger.can.error_passive = can_error_passive;
    charger.can.last_error = can_last_error;
    charger.can.tx_error_count = can_tx_error_count;
    charger.can.rx_error_count = can_rx_error_count;
    charger.can.rx_count = can_rx_count;
    charger.can.rx_api_errors = can_rx_api_errors;
    charger.can.fifo_lost = can_rx_fifo_lost;
    charger.can.slot_overflow = can_rx_slot_overflow;
    charger.can.hal_error = can_hal_error;
  }
}



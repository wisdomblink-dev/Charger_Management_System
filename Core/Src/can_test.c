#include "can_test.h"
#include "fdcan.h"
#include "scheduler.h"
#include "charger.h"
#include "can_config.h"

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

/* Called after CubeMX MX_FDCAN1_Init but before filter setup/Start.
 * No other FDCAN instance may be active: kernel divider/clock is shared on G4. */
static HAL_StatusTypeDef CAN_ApplyAppConfig(void)
{
  uint32_t kernel_hz = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_FDCAN);
  uint32_t prescaler = AppCAN_Prescaler(kernel_hz);
  charger.can.kernel_clock_hz = kernel_hz;
  if (!prescaler) { charger.can.config_error = 1; return HAL_ERROR; }
  /* Already INIT/READY after CubeMX init: configure without clock/pin teardown. */
  hfdcan1.Init.ClockDivider = FDCAN_CLOCK_DIV1;
  hfdcan1.Init.FrameFormat = FDCAN_FRAME_CLASSIC;
  hfdcan1.Init.Mode = FDCAN_MODE_NORMAL;
  hfdcan1.Init.AutoRetransmission = DISABLE;
  hfdcan1.Init.TransmitPause = DISABLE;
  hfdcan1.Init.ProtocolException = DISABLE;
  hfdcan1.Init.NominalPrescaler = prescaler;
  hfdcan1.Init.NominalTimeSeg1 = APP_CAN_SEG1_TQ;
  hfdcan1.Init.NominalTimeSeg2 = APP_CAN_SEG2_TQ;
  hfdcan1.Init.NominalSyncJumpWidth = APP_CAN_SJW_TQ;
  hfdcan1.Init.DataPrescaler = 1;
  hfdcan1.Init.DataTimeSeg1 = 1;
  hfdcan1.Init.DataTimeSeg2 = 1;
  hfdcan1.Init.DataSyncJumpWidth = 1;
  hfdcan1.Init.StdFiltersNbr = 0;
  hfdcan1.Init.ExtFiltersNbr = 0;
  hfdcan1.Init.TxFifoQueueMode = FDCAN_TX_FIFO_OPERATION;
  if (HAL_FDCAN_Init(&hfdcan1) != HAL_OK)
    { charger.can.config_error = 3; return HAL_ERROR; }
  /* Read hardware back rather than reporting only the requested bitrate. */
  uint32_t nbtp = hfdcan1.Instance->NBTP;
  uint32_t expected = ((APP_CAN_SJW_TQ-1U) << FDCAN_NBTP_NSJW_Pos) |
                      ((APP_CAN_SEG1_TQ-1U) << FDCAN_NBTP_NTSEG1_Pos) |
                      ((APP_CAN_SEG2_TQ-1U) << FDCAN_NBTP_NTSEG2_Pos) |
                      ((prescaler-1U) << FDCAN_NBTP_NBRP_Pos);
  charger.can.nbtp = nbtp;
  charger.can.ckdiv = FDCAN_CONFIG->CKDIV;
  if (nbtp != expected || charger.can.ckdiv != FDCAN_CLOCK_DIV1)
    { charger.can.config_error = 4; return HAL_ERROR; }
  charger.can.nominal_prescaler = prescaler;
  charger.can.bitrate = kernel_hz / prescaler / APP_CAN_BIT_TQ;
  return HAL_OK;
}

void CAN_Test_Init(void)
{
  Charger_Init();
  can_ready = 0;
  can_init_step = charger.can.init_step = 10; /* Apply application timing. */
  if (CAN_ApplyAppConfig() != HAL_OK) return;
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
  charger.can.poll_count++;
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
    charger.can.cccr = hfdcan1.Instance->CCCR;
    charger.can.nbtp = hfdcan1.Instance->NBTP;
    charger.can.ckdiv = FDCAN_CONFIG->CKDIV;
    charger.can.rx_fifo_status = hfdcan1.Instance->RXF0S;
    charger.can.rx_pin_high = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_11) == GPIO_PIN_SET;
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






#include "can_test.h"
#include "fdcan.h"

/* Board B: change ID to 0x102 and first byte to 0xB1. */
volatile uint32_t can_tx_enabled = 1;
volatile uint32_t can_tx_id = 0x101;
volatile uint32_t can_tx_period_ms = 500;
volatile uint8_t can_tx_data[8] = {0xA1,0x12,0x34,0x56,0x78,0x9A,0xBC,0xDE};
volatile uint32_t can_ready, can_init_step, can_hal_error;
volatile uint32_t can_tx_queued, can_tx_ok, can_tx_failed, can_tx_api_errors;
volatile uint32_t can_rx_count, can_rx_id, can_rx_length, can_rx_extended;
volatile uint8_t can_rx_data[8];
volatile uint32_t can_rx_tick, can_rx_api_errors, can_rx_fifo_lost;
volatile uint32_t can_bus_off, can_error_passive, can_last_error;
volatile uint32_t can_tx_error_count, can_rx_error_count;
static uint32_t pending, last_tx, last_status;

void CAN_Test_Init(void)
{
  can_init_step = 1;
  if (HAL_FDCAN_ConfigGlobalFilter(&hfdcan1, FDCAN_ACCEPT_IN_RX_FIFO0,
      FDCAN_ACCEPT_IN_RX_FIFO0, FDCAN_REJECT_REMOTE, FDCAN_REJECT_REMOTE) != HAL_OK)
    return;
  can_init_step = 2;
  if (HAL_FDCAN_Start(&hfdcan1) != HAL_OK) return;
  can_init_step = 3;
  can_ready = 1;
}

void CAN_Test_Poll(void)
{
  uint32_t now = HAL_GetTick();
  FDCAN_RxHeaderTypeDef rx;
  uint8_t data[64];
  if (!can_ready) { can_hal_error = HAL_FDCAN_GetError(&hfdcan1); return; }
  if (pending && !HAL_FDCAN_IsTxBufferMessagePending(&hfdcan1, pending))
  {
    if (hfdcan1.Instance->TXBTO & pending) can_tx_ok++;
    else can_tx_failed++;
    pending = 0;
  }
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
    can_rx_count++;
  }
  if ((uint32_t)(now - last_status) >= 100)
  {
    FDCAN_ProtocolStatusTypeDef status = {0};
    FDCAN_ErrorCountersTypeDef errors = {0};
    last_status = now;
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
  }
  if (can_tx_enabled && !pending && !can_bus_off &&
      (uint32_t)(now - last_tx) >= (can_tx_period_ms ? can_tx_period_ms : 1))
  {
    FDCAN_TxHeaderTypeDef tx = {0};
    uint32_t id = can_tx_id;
    last_tx = now;
    if (id > 0x7FF) { can_tx_api_errors++; return; }
    tx.Identifier = id;
    tx.IdType = FDCAN_STANDARD_ID;
    tx.TxFrameType = FDCAN_DATA_FRAME;
    tx.DataLength = FDCAN_DLC_BYTES_8;
    tx.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    tx.BitRateSwitch = FDCAN_BRS_OFF;
    tx.FDFormat = FDCAN_CLASSIC_CAN;
    tx.TxEventFifoControl = FDCAN_NO_TX_EVENTS;
    for (uint32_t i = 0; i < 8; i++) data[i] = can_tx_data[i];
    if (HAL_FDCAN_AddMessageToTxFifoQ(&hfdcan1, &tx, data) == HAL_OK)
    {
      pending = HAL_FDCAN_GetLatestTxFifoQRequestBuffer(&hfdcan1);
      can_tx_queued++;
    }
    else can_tx_api_errors++;
  }
}

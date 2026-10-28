#ifndef CHARGER_H
#define CHARGER_H
#include <stdint.h>
#define CHARGER_NEST_STATUS_ID 0x1E4U /* Observed device COB-ID, not a universal ID. */
#define CHARGER_NEST_HEARTBEAT_ID 0x764U
#define CHARGER_STATUS_TIMEOUT_MS 1000U /* Local policy, not manufacturer watchdog. */
#define CHARGER_HEARTBEAT_TIMEOUT_MS 3000U

typedef enum { CHARGER_RX_NEVER, CHARGER_RX_FRESH, CHARGER_RX_TIMEOUT } ChargerRxState;
typedef enum { CHARGER_WAITING, CHARGER_READY, CHARGER_CHARGING, CHARGER_FAULT,
               CHARGER_STATE_UNKNOWN = 255 } ChargerState;
typedef enum { CHARGER_NMT_BOOT=0, CHARGER_NMT_STOPPED=4, CHARGER_NMT_OPERATIONAL=5,
               CHARGER_NMT_PREOP=127, CHARGER_NMT_UNKNOWN=255 } ChargerNmt;
typedef enum { CHARGER_FAULT_NONE, CHARGER_FAULT_RESETTABLE,
               CHARGER_FAULT_SERVICE, CHARGER_FAULT_RESET_OR_SERVICE,
               CHARGER_FAULT_UNDOCUMENTED } ChargerFaultClass;
typedef struct {
  ChargerRxState state;
  uint32_t count, last_ms, period_ms, age_ms;
  uint8_t length, data[8];
} ChargerRx;
typedef struct {
  uint32_t valid; /* Historical decode exists; consult rx.state for freshness. */
  uint16_t power_raw; /* 1/16 W, manual p16 Power Usage. */
  float power_w;
  uint32_t power_mw;
  uint8_t state_raw;
  ChargerState state;
  uint8_t nmt_raw;
  ChargerNmt nmt;
} ChargerStatus;
typedef struct {
  uint32_t valid;
  uint16_t fault_code;
  uint8_t warning_code;
  uint8_t fault_active, warning_active, fault_known, warning_known;
  ChargerFaultClass fault_class;
  const char *fault_text;
  const char *warning_text;
} ChargerAlarm;
typedef struct {
  uint32_t ready, init_step, hal_error, bitrate;
  uint32_t kernel_clock_hz, nominal_prescaler, config_error;
  uint32_t poll_count, nbtp, ckdiv, cccr, rx_fifo_status, rx_pin_high;
  uint32_t rx_count, rx_api_errors, fifo_lost, slot_overflow;
  uint32_t tx_error_count, rx_error_count, last_error, error_passive, bus_off;
  uint32_t bus_off_count;
} ChargerCan;
typedef struct {
  uint32_t node_id, status_id, heartbeat_id;
  uint32_t communication_ok; /* Both streams fresh + operational + local CAN ready. */
  uint32_t invalid_frames, ignored_frames, heartbeat_boot_count;
  ChargerStatus status;
  ChargerAlarm alarm;
  struct { ChargerRx status, heartbeat; } rx;
  ChargerCan can;
} Charger;
extern volatile Charger charger;
void Charger_Init(void);
void Charger_OnFrame(uint32_t id, uint32_t extended, uint32_t remote,
                     uint32_t fd, uint32_t length, const uint8_t *data, uint32_t now);
void Charger_Monitor(uint32_t now);
#endif



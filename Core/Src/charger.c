#include "charger.h"

volatile Charger charger;
typedef struct { uint16_t code; ChargerFaultClass category; const char *text; } FaultInfo;
/* CAN protocol manual rev Jan-2024 p18, Nest faults only. */
static const FaultInfo faults[] = {
 {1101,CHARGER_FAULT_RESETTABLE,"Grid overvoltage"},
 {1102,CHARGER_FAULT_RESETTABLE,"Grid overcurrent"},
 {1104,CHARGER_FAULT_RESET_OR_SERVICE,"Internal DC overcurrent"},
 {1105,CHARGER_FAULT_RESETTABLE,"Alignment or airgap"},
 {1112,CHARGER_FAULT_SERVICE,"Electronics temperature sensor 1"},
 {1113,CHARGER_FAULT_SERVICE,"Electronics temperature sensor 2"},
 {1114,CHARGER_FAULT_SERVICE,"Rectifier temperature sensor 1"},
 {1115,CHARGER_FAULT_SERVICE,"Rectifier temperature sensor 2"},
 {1116,CHARGER_FAULT_SERVICE,"Pad heatsink temperature sensor 1"},
 {1117,CHARGER_FAULT_SERVICE,"Pad heatsink temperature sensor 2"},
 {1118,CHARGER_FAULT_SERVICE,"Coil temperature sensor 1"},
 {1119,CHARGER_FAULT_SERVICE,"Coil temperature sensor 2"},
 {1120,CHARGER_FAULT_RESETTABLE,"Electronics overtemperature"},
 {1121,CHARGER_FAULT_RESETTABLE,"Rectifier overtemperature"},
 {1122,CHARGER_FAULT_RESETTABLE,"Pad heatsink overtemperature"},
 {1123,CHARGER_FAULT_RESETTABLE,"Coil overtemperature"},
 {1124,CHARGER_FAULT_RESETTABLE,"Bird-Nest communication lost"},
 {1125,CHARGER_FAULT_SERVICE,"Internal clock failed"},
 {1126,CHARGER_FAULT_RESETTABLE,"Grid switched off"},
 {1127,CHARGER_FAULT_SERVICE,"Wireless link hardware failed"},
 {1135,CHARGER_FAULT_RESETTABLE,"Wrong Bird type"},
 {1136,CHARGER_FAULT_SERVICE,"Internal current sensor reference"},
 {1137,CHARGER_FAULT_RESETTABLE,"CAN timeout"},
 {1138,CHARGER_FAULT_RESET_OR_SERVICE,"Nest pad not found"},
 {1139,CHARGER_FAULT_RESETTABLE,"Nest wallbox-pad communication lost"},
 {1151,CHARGER_FAULT_SERVICE,"Electronics temperature sensor"},
 {1152,CHARGER_FAULT_SERVICE,"Rectifier temperature sensor"},
 {1153,CHARGER_FAULT_SERVICE,"Coil temperature sensor"},
 {1162,CHARGER_FAULT_RESETTABLE,"Software protection watchdog reset"}
};
static uint16_t U16LE(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static void Alarm_Update(uint16_t fault, uint8_t warning)
{
  charger.alarm.fault_code = fault;
  charger.alarm.warning_code = warning;
  charger.alarm.fault_active = fault != 0;
  charger.alarm.warning_active = warning != 0;
  charger.alarm.fault_known = fault == 0;
  charger.alarm.fault_class = fault ? CHARGER_FAULT_UNDOCUMENTED : CHARGER_FAULT_NONE;
  charger.alarm.fault_text = fault ? "Undocumented fault" : "None";
  for (uint32_t i=0; i < sizeof(faults)/sizeof(faults[0]); i++)
    if (fault == faults[i].code) {
      charger.alarm.fault_known = 1;
      charger.alarm.fault_class = faults[i].category;
      charger.alarm.fault_text = faults[i].text;
      break;
    }
  charger.alarm.warning_known = 1;
  switch (warning) { /* p19 Nest warnings: 051/052/053 are decimal codes. */
    case 0: charger.alarm.warning_text = "None"; break;
    case 51: charger.alarm.warning_text = "Electronics temperature derating"; break;
    case 52: charger.alarm.warning_text = "Rectifier temperature derating"; break;
    case 53: charger.alarm.warning_text = "Coil temperature derating"; break;
    default: charger.alarm.warning_known=0;
             charger.alarm.warning_text="Undocumented warning"; break;
  }
  charger.alarm.valid = 1;
}
static void Record(volatile ChargerRx *rx, const uint8_t *data, uint32_t len, uint32_t now)
{
  rx->period_ms = rx->count ? now-rx->last_ms : 0;
  rx->last_ms = now;
  rx->age_ms = 0;
  rx->length = (uint8_t)len;
  for (uint32_t i=0; i<8; i++) rx->data[i] = i<len ? data[i] : 0;
  rx->count++;
  rx->state = CHARGER_RX_FRESH;
}
void Charger_Init(void)
{
  charger = (Charger){0};
  charger.node_id = 0x64;
  charger.status_id = CHARGER_NEST_STATUS_ID;
  charger.heartbeat_id = CHARGER_NEST_HEARTBEAT_ID;
  charger.status.state = CHARGER_STATE_UNKNOWN;
  charger.status.nmt = CHARGER_NMT_UNKNOWN;
  charger.alarm.fault_text = "Not received";
  charger.alarm.warning_text = "Not received";
  /* bitrate is populated only after successful application CAN configuration. */
}
void Charger_OnFrame(uint32_t id, uint32_t extended, uint32_t remote,
                     uint32_t fd, uint32_t len, const uint8_t *data, uint32_t now)
{
  if (id != CHARGER_NEST_STATUS_ID && id != CHARGER_NEST_HEARTBEAT_ID)
    { charger.ignored_frames++; return; }
  if (extended || remote || fd || !data ||
      len != (id == CHARGER_NEST_STATUS_ID ? 6U : 1U))
    { charger.invalid_frames++; return; }
  if (id == CHARGER_NEST_STATUS_ID)
  {
    /* Manual p16: Power u16 LE, Fault u16 LE, Warning u8, State u8. */
    charger.status.power_raw = U16LE(data);
    charger.status.power_w = U16LE(data) / 16.0f;
    charger.status.power_mw = ((uint32_t)U16LE(data)*1000U + 8U)/16U;
    charger.status.state_raw = data[5];
    charger.status.state = data[5]<=3 ? (ChargerState)data[5] : CHARGER_STATE_UNKNOWN;
    Alarm_Update(U16LE(data+2), data[4]);
    charger.status.valid = 1;
    Record(&charger.rx.status, data, len, now);
  }
  else
  {
    charger.status.nmt_raw = data[0];
    switch (data[0]) {
      case 0: case 4: case 5: case 127: charger.status.nmt=(ChargerNmt)data[0]; break;
      default: charger.status.nmt=CHARGER_NMT_UNKNOWN; break;
    }
    if (!data[0]) { /* Boot invalidates previous application values until a new PDO. */
      charger.heartbeat_boot_count++;
      charger.status.valid = charger.alarm.valid = 0;
      charger.rx.status = (ChargerRx){0};
    }
    Record(&charger.rx.heartbeat, data, len, now);
  }
}
void Charger_Monitor(uint32_t now)
{
  volatile ChargerRx *rx[2] = {&charger.rx.status, &charger.rx.heartbeat};
  const uint32_t timeout[2] = {CHARGER_STATUS_TIMEOUT_MS, CHARGER_HEARTBEAT_TIMEOUT_MS};
  for (uint32_t i=0; i<2; i++) if (rx[i]->count) {
    rx[i]->age_ms = now-rx[i]->last_ms;
    rx[i]->state = rx[i]->age_ms >= timeout[i] ? CHARGER_RX_TIMEOUT : CHARGER_RX_FRESH;
  }
  charger.communication_ok = charger.can.ready && !charger.can.bus_off &&
    charger.status.valid && charger.rx.status.state == CHARGER_RX_FRESH &&
    charger.rx.heartbeat.state == CHARGER_RX_FRESH && charger.status.nmt == CHARGER_NMT_OPERATIONAL;
}


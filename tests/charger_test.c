#include "charger.h"
#include <assert.h>
#include <stdio.h>
static void frame(uint32_t id, const uint8_t *data, uint32_t len, uint32_t now)
{ Charger_OnFrame(id,0,0,0,len,data,now); }
int main(void)
{
  const uint8_t hb[]={5};
  const uint8_t status[]={21,1,0,0,0,1};
  const uint8_t fault[]={0,0,0x71,0x04,51,3}; /* decimal fault 1137 */
  Charger_Init();
  assert(charger.rx.status.state==CHARGER_RX_NEVER && !charger.alarm.valid);
  charger.can.ready=1;
  frame(0x764,hb,1,100);
  frame(0x1E4,status,6,200);
  Charger_Monitor(200);
  assert(charger.status.power_raw==277 && charger.status.power_w==17.3125f);
  assert(charger.status.power_mw==17313 && charger.status.state==CHARGER_READY);
  assert(charger.communication_ok && !charger.alarm.fault_active);
  frame(0x1E4,status,5,300);
  Charger_OnFrame(0x1E4,1,0,0,6,status,300);
  Charger_OnFrame(0x1E4,0,1,0,6,status,300);
  Charger_OnFrame(0x1E4,0,0,1,6,status,300);
  assert(charger.invalid_frames==4 && charger.rx.status.count==1);
  frame(0x1E4,fault,6,400);
  assert(charger.alarm.fault_code==1137 && charger.alarm.fault_known);
  assert(charger.alarm.fault_class==CHARGER_FAULT_RESETTABLE);
  assert(charger.alarm.warning_code==51 && charger.alarm.warning_known);
  assert(charger.status.state==CHARGER_FAULT);
  Charger_Monitor(1400);
  assert(charger.rx.status.state==CHARGER_RX_TIMEOUT && !charger.communication_ok);
  assert(charger.alarm.fault_code==1137); /* Timeout preserves history. */
  Charger_Monitor(3100);
  assert(charger.rx.heartbeat.state==CHARGER_RX_TIMEOUT);
  frame(0x1E4,status,6,3200); frame(0x764,hb,1,3200); Charger_Monitor(3200);
  assert(charger.communication_ok);
  const uint8_t boot[]={0}; frame(0x764,boot,1,3300); Charger_Monitor(3300);
  assert(!charger.communication_ok && !charger.status.valid && !charger.alarm.valid);
  const uint8_t unknown[]={255,255,255,255,255,255};
  frame(0x1E4,unknown,6,3400);
  assert(charger.status.state==CHARGER_STATE_UNKNOWN);
  assert(!charger.alarm.fault_known && !charger.alarm.warning_known);
  Charger_Init(); charger.can.ready=1;
  frame(0x1E4,status,6,0xFFFFFFF0U); frame(0x764,hb,1,0xFFFFFFF0U);
  Charger_Monitor(0x20);
  assert(charger.rx.status.age_ms==48 && charger.communication_ok);
  puts("PASS: decoding, invalid frames, alarms, timeouts, recovery, boot, tick wrap");
  return 0;
}

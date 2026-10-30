#include "display.h"
#include "charger.h"
#include "charge_mode.h"
#include "hmi.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

static void Append(char *out, const char *message)
{
  size_t used=strlen(out), length=strlen(message);
  if (used+length+(used?3U:0U)>=HMI_TEXT_SIZE) return;
  if (used) { memcpy(out+used," | ",3); used+=3; }
  for(size_t i=0;i<length;i++) out[used+i]=(char)toupper((unsigned char)message[i]);
  out[used+length]=0;
}
void Display_Update100ms(void)
{
  char power[24], errors[HMI_TEXT_SIZE]={0};
  const char *equipment="STATUS UNAVAILABLE", *can="CONNECTING";
  uint32_t status_fresh=charger.status.valid && charger.rx.status.state==CHARGER_RX_FRESH;
  uint32_t usable=status_fresh && charger.communication_ok;
  if (usable) switch(charger.status.state) {
    case CHARGER_WAITING: equipment="WAITING"; break;
    case CHARGER_READY: equipment="READY TO CHARGE"; break;
    case CHARGER_CHARGING: equipment="CHARGING"; break;
    case CHARGER_FAULT: equipment="DEVICE FAULT"; break;
    default: equipment="UNKNOWN DEVICE STATE"; break;
  }
  if (!usable) strcpy(power,"-- kW");
  else {
    uint32_t tenths=(charger.status.power_mw+50000U)/100000U;
    snprintf(power,sizeof(power),"%lu.%lu kW",(unsigned long)(tenths/10U),(unsigned long)(tenths%10U));
  }
  if (charger.can.config_error || !charger.can.ready) can="CAN INIT FAILED";
  else if(charger.can.bus_off) can="BUS OFF";
  else if(charger.can.error_passive) can="ERROR PASSIVE";
  else if(charger.can.hal_error) can="CAN DRIVER ERROR";
  else if(charger.rx.status.state==CHARGER_RX_TIMEOUT || charger.rx.heartbeat.state==CHARGER_RX_TIMEOUT) can="COMMUNICATION LOST";
  else if(charger.rx.status.state==CHARGER_RX_NEVER || charger.rx.heartbeat.state==CHARGER_RX_NEVER) can="WAITING FOR DATA";
  else switch(charger.status.nmt) {
    case CHARGER_NMT_OPERATIONAL: can="CAN ONLINE"; break;
    case CHARGER_NMT_PREOP: can="PRE-OPERATIONAL"; break;
    case CHARGER_NMT_STOPPED: can="NODE STOPPED"; break;
    case CHARGER_NMT_BOOT: can="NODE BOOTING"; break;
    default: can="UNKNOWN NODE STATE"; break;
  }
  if(charge_mode.input_conflict) Append(errors,"INPUT CONFLICT: WIRELESS AND WIRED");
  if(charger.can.config_error || !charger.can.ready) Append(errors,"CAN INITIALIZATION FAILED");
  else if(charger.can.bus_off) Append(errors,"CAN BUS OFF");
  else if(charger.can.error_passive) Append(errors,"CAN ERROR PASSIVE");
  if(charger.can.hal_error) Append(errors,"CAN DRIVER ERROR");
  if(charger.rx.status.state==CHARGER_RX_TIMEOUT) Append(errors,"STATUS MESSAGE TIMEOUT");
  if(charger.rx.heartbeat.state==CHARGER_RX_TIMEOUT) Append(errors,"HEARTBEAT TIMEOUT");
  if(status_fresh && charger.alarm.valid) {
    if(charger.alarm.fault_active) Append(errors,charger.alarm.fault_text ? charger.alarm.fault_text : "UNRECOGNIZED DEVICE FAULT");
    if(charger.alarm.warning_active) Append(errors,charger.alarm.warning_text ? charger.alarm.warning_text : "UNRECOGNIZED DEVICE WARNING");
    if(charger.status.state==CHARGER_FAULT && !charger.alarm.fault_active) Append(errors,"DEVICE FAULT");
  }
  if(!errors[0]) Append(errors,status_fresh && charger.alarm.valid ? "NO ERRORS" : "DEVICE STATUS UNAVAILABLE");
  for(uint32_t i=0;i<4;i++) HMI_BindFieldPage(i,0);
  HMI_SetText(0,"tEquip",equipment);
  HMI_SetText(1,"tPower",power);
  HMI_SetText(2,"tCan",can);
  HMI_SetText(3,"tError",errors);
}

#include "display.h"
#include "charger.h"
#include "charge_mode.h"
#include "hmi.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
volatile Charger charger;
volatile ChargeModeState charge_mode;
static char values[4][HMI_TEXT_SIZE];
void HMI_BindFieldPage(uint32_t slot,uint32_t page) { assert(slot<4 && page==0); }
int HMI_SetText(uint32_t slot,const char *name,const char *text)
{ assert(slot<4 && name && strlen(text)<HMI_TEXT_SIZE); strcpy(values[slot],text); return 1; }
int main(void)
{
 Display_Update100ms(); assert(!strcmp(values[1],"-- kW"));
 charger.can.ready=1; charger.communication_ok=1;
 charger.status.valid=charger.alarm.valid=1;
 charger.rx.status.state=charger.rx.heartbeat.state=CHARGER_RX_FRESH;
 charger.status.nmt=CHARGER_NMT_OPERATIONAL; charger.status.state=CHARGER_READY;
 charger.status.power_mw=600000; Display_Update100ms();
 assert(!strcmp(values[0],"READY TO CHARGE") && !strcmp(values[1],"0.6 kW"));
 assert(!strcmp(values[2],"CAN ONLINE") && !strcmp(values[3],"NO ERRORS"));
 charger.status.power_mw=28000; Display_Update100ms(); assert(!strcmp(values[1],"0.0 kW"));
 charge_mode.input_conflict=1; charger.alarm.fault_active=charger.alarm.warning_active=1;
 charger.alarm.fault_text="CAN timeout"; charger.alarm.warning_text="Electronics temperature derating";
 Display_Update100ms(); assert(strstr(values[3],"INPUT CONFLICT") && strstr(values[3],"CAN TIMEOUT") && strstr(values[3],"DERATING"));
 charger.communication_ok=0; charger.rx.status.state=CHARGER_RX_TIMEOUT;
 Display_Update100ms(); assert(!strcmp(values[1],"-- kW") && !strcmp(values[0],"STATUS UNAVAILABLE"));
 assert(strstr(values[3],"STATUS MESSAGE TIMEOUT") && !strstr(values[3],"DERATING"));
 charger.can.bus_off=1; Display_Update100ms(); assert(!strcmp(values[2],"BUS OFF"));
 puts("PASS: English display, kW scaling, stale suppression, combined alarms and page binding");
 return 0;
}

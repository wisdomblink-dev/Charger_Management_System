#include "charge_mode.h"
#include <assert.h>
#include <stdio.h>
static uint32_t page=99, requests;
void HMI_RequestPage(uint32_t p) { page=p; requests++; }
int main(void)
{
  ChargeMode_Init();
  ChargeMode_Update(1,1,0); ChargeMode_Update(1,1,29); assert(!requests);
  ChargeMode_Update(1,1,30); assert(page==2 && charge_mode.valid && !charge_mode.input_conflict);
  ChargeMode_Update(0,1,40); ChargeMode_Update(1,1,45);
  ChargeMode_Update(0,1,50); ChargeMode_Update(0,1,79); assert(page==2);
  ChargeMode_Update(0,1,80); assert(page==0);
  ChargeMode_Update(0,0,90); ChargeMode_Update(0,0,120);
  assert(page==2 && requests==3 && !charge_mode.input_conflict && charge_mode.mode==MODE_NONE);
  ChargeMode_Update(0,0,125); assert(charge_mode.conflict_count==0 && requests==3);
  ChargeMode_Update(1,0,130); ChargeMode_Update(1,0,160);
  assert(page==1 && !charge_mode.input_conflict);
  ChargeMode_Init(); requests=0; page=99;
  ChargeMode_Update(0,0,0); ChargeMode_Update(0,0,30); assert(requests==1 && page==2 && charge_mode.mode==MODE_NONE && !charge_mode.input_conflict);
  ChargeMode_Init();
  ChargeMode_Update(0,1,0xFFFFFFF0U); ChargeMode_Update(0,1,0x10);
  assert(page==0 && charge_mode.valid);
  assert(charge_mode.raw_wls==0 && charge_mode.raw_wld==1);
  assert(charge_mode.stable_wls==1 && charge_mode.stable_wld==0);
  puts("PASS: all input pairs, debounce, equal-level no selection, startup LOW/LOW, tick wrap");
  return 0;
}



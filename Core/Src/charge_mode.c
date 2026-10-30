#include "charge_mode.h"
#include "hmi.h"
volatile ChargeModeState charge_mode;
static uint32_t candidate, candidate_ms, candidate_valid;
void ChargeMode_Init(void)
{
  charge_mode=(ChargeModeState){0};
  candidate=candidate_ms=candidate_valid=0;
}
void ChargeMode_Update(uint32_t wls, uint32_t wld, uint32_t now)
{
  charge_mode.raw_wls=!!wls; charge_mode.raw_wld=!!wld;
  uint32_t wls_selected=CHARGE_MODE_ACTIVE_LOW ? !wls : !!wls;
  uint32_t wld_selected=CHARGE_MODE_ACTIVE_LOW ? !wld : !!wld;
  uint32_t bits=wls_selected|(wld_selected<<1);
  if (!candidate_valid || bits!=candidate) {
    candidate=bits; candidate_ms=now; candidate_valid=1; return;
  }
  if ((uint32_t)(now-candidate_ms)<CHARGE_MODE_DEBOUNCE_MS) return;
  if (charge_mode.valid && (charge_mode.stable_wls | (charge_mode.stable_wld<<1))==bits) return;

  charge_mode.stable_wls=bits&1; charge_mode.stable_wld=(bits>>1)&1;
  charge_mode.mode=(bits==1) ? MODE_WIRELESS : (bits==2) ? MODE_WIRED : MODE_NONE;
  charge_mode.valid=1; charge_mode.transitions++;
  /* Both equal levels mean no selection under the current operating policy. */
  charge_mode.input_conflict=0;
  HMI_RequestPage(bits==1 ? 0 : bits==2 ? 1 : 2);
}



#ifndef CHARGE_MODE_H
#define CHARGE_MODE_H
#include <stdint.h>
#define CHARGE_MODE_DEBOUNCE_MS 30U
/* 1: pull-up system, LOW=selected. 0: HIGH=selected. */
#define CHARGE_MODE_ACTIVE_LOW 1U
typedef enum { MODE_NONE=0, MODE_WIRELESS=1, MODE_WIRED=2, MODE_CONFLICT=3 } ChargeMode;
typedef struct {
  uint32_t raw_wls, raw_wld; /* Electrical levels: 0=LOW, 1=HIGH. */
  uint32_t valid, stable_wls, stable_wld; /* Debounced selection: 1=selected. */
  ChargeMode mode;
  uint32_t input_conflict, conflict_count, transitions;
} ChargeModeState;
extern volatile ChargeModeState charge_mode;
void ChargeMode_Init(void);
/* Pass raw GPIO levels (0=LOW, 1=HIGH). Polarity is converted here once. */
void ChargeMode_Update(uint32_t wls, uint32_t wld, uint32_t now);
#endif


#include "can_config.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
  uint32_t expected = 170000000U / APP_CAN_BITRATE_BPS / APP_CAN_BIT_TQ;
  assert(AppCAN_Prescaler(170000000U) == expected);
  assert(AppCAN_Prescaler(0) == 0);
  assert(AppCAN_Prescaler(169999999U) == 0);
  assert(AppCAN_Prescaler(APP_CAN_BITRATE_BPS * APP_CAN_BIT_TQ) == 1);
  puts("PASS: exact timing and invalid-clock rejection");
  return 0;
}

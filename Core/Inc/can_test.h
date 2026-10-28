#ifndef CAN_TEST_H
#define CAN_TEST_H
#include "main.h"
/* Change defaults in can_test.c, or edit these volatile values in debugger. */
extern volatile uint32_t can_tx_enabled, can_tx_id, can_tx_period_ms;
extern volatile uint8_t can_tx_data[8];
void CAN_Test_Init(void);
void CAN_Test_Poll(void);
#endif

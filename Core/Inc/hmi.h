#ifndef HMI_H
#define HMI_H
#include <stdint.h>
#define HMI_FIELD_COUNT 16U
#define HMI_TEXT_SIZE 48U
/* Slots coalesce pending changes: only the latest desired value is retained.
 * Call setters and Poll from main only. USART1 is exclusively owned by HMI. */
typedef struct {
  uint32_t tx_commands, tx_errors, uart_errors, rx_bytes;
  uint32_t ack_ok, ack_error, last_return, rx_overflow, invalid_values;
  uint32_t busy, pending_fields;
} HmiDiagnostics;
typedef struct {
  char text[HMI_TEXT_SIZE];
  uint32_t number, x_tenths;
} HmiTest;
extern volatile HmiDiagnostics hmi;
extern volatile HmiTest hmi_test;
void HMI_Init(uint32_t now);
void HMI_Poll(uint32_t now);
void HMI_Test100ms(void);
/* Names e.g. t0 or page0.t0; stable name/type per slot until re-init. */
int HMI_SetText(uint32_t slot, const char *name, const char *text);
int HMI_SetNumber(uint32_t slot, const char *name, uint32_t value);
#endif

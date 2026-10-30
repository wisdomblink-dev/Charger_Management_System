#ifndef HMI_H
#define HMI_H
#include <stdint.h>
#define HMI_FIELD_COUNT 16U
#define HMI_TEXT_SIZE 256U
/* Slots coalesce pending changes: only the latest desired value is retained.
 * Call setters and Poll from main only. USART1 is exclusively owned by HMI. */
typedef struct {
  uint32_t tx_commands, tx_errors, uart_errors, rx_bytes;
  uint32_t ack_ok, ack_error, last_return, rx_overflow, invalid_values;
  uint32_t busy, pending_fields;
  uint32_t page_control, desired_page, current_page, page_valid;
  uint32_t page_rx_count, page_last_ms, page_age_ms, page_tx_count;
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
void HMI_RequestPage(uint32_t page);
void HMI_BindFieldPage(uint32_t slot, uint32_t page);
/* Names e.g. t0 or page0.t0; stable name/type per slot until re-init. */
int HMI_SetText(uint32_t slot, const char *name, const char *text);
int HMI_SetNumber(uint32_t slot, const char *name, uint32_t value);
#endif




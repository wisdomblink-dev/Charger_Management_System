#ifndef CAN_CONFIG_H
#define CAN_CONFIG_H
#include <stdint.h>
/* Application-owned Classic CAN timing. CubeMX regeneration does not overwrite this file.
 * 170 MHz: 1 Mbps -> prescaler 10; 500 kbps -> 20; 250 kbps -> 40.
 * Keep 17 TQ/bit for these rates. Applies to FDCAN1 only, before Start. */
#ifndef APP_CAN_BITRATE_BPS
#define APP_CAN_BITRATE_BPS 1000000U
#endif
#define APP_CAN_SEG1_TQ 13U
#define APP_CAN_SEG2_TQ 3U
#define APP_CAN_SJW_TQ 3U
#define APP_CAN_BIT_TQ (1U + APP_CAN_SEG1_TQ + APP_CAN_SEG2_TQ)
#if APP_CAN_BITRATE_BPS == 0 || APP_CAN_BITRATE_BPS > 1000000U
#error "Classic CAN bitrate must be 1..1000000 bit/s"
#endif
#if APP_CAN_SEG1_TQ < 1 || APP_CAN_SEG1_TQ > 256 || APP_CAN_SEG2_TQ < 1 || APP_CAN_SEG2_TQ > 128
#error "Invalid nominal timing segments"
#endif
#if APP_CAN_SJW_TQ < 1 || APP_CAN_SJW_TQ > APP_CAN_SEG2_TQ
#error "SJW must be 1..SEG2"
#endif
/* Return 0 if the real kernel clock cannot produce this bitrate exactly.
 * ClockDivider is forced to DIV1 by the application. */
static inline uint32_t AppCAN_Prescaler(uint32_t kernel_hz)
{
  const uint32_t divisor = APP_CAN_BITRATE_BPS * APP_CAN_BIT_TQ;
  uint32_t prescaler = kernel_hz / divisor;
  if (!kernel_hz || kernel_hz % divisor || prescaler < 1U || prescaler > 512U)
    return 0;
  return prescaler;
}
#endif

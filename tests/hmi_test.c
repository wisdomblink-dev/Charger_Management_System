#include "hmi.h"
#include "usart.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
UART_HandleTypeDef huart1;
static uint8_t *rx_target, *inflight;
static uint16_t inflight_len;
static char sent[96];
static uint32_t sends;
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *);
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *);
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *u,uint8_t *p,uint16_t len)
{ assert(u==&huart1 && len==1); rx_target=p; u->RxState=HAL_UART_STATE_BUSY; return HAL_OK; }
HAL_StatusTypeDef HAL_UART_Transmit_IT(UART_HandleTypeDef *u,uint8_t *p,uint16_t len)
{
  assert(u->gState==HAL_UART_STATE_READY && len<sizeof(sent));
  inflight=p; inflight_len=len;
  memcpy(sent,p,len); sent[len]=0;
  assert(p[len-1]==255 && p[len-2]==255 && p[len-3]==255);
  u->gState=HAL_UART_STATE_BUSY; sends++; return HAL_OK;
}
static void complete(void)
{
  assert(!memcmp(sent,inflight,inflight_len)); /* No overwrite of in-flight buffer. */
  huart1.gState=HAL_UART_STATE_READY;
  HAL_UART_TxCpltCallback(&huart1);
}
static void reply(uint8_t code)
{
  uint8_t bytes[]={code,255,255,255};
  for(uint32_t i=0;i<4;i++){ *rx_target=bytes[i]; huart1.RxState=HAL_UART_STATE_READY; HAL_UART_RxCpltCallback(&huart1); }
}
int main(void)
{
  HMI_Init(0); HMI_Test100ms(); HMI_Poll(999); assert(!sends);
  HMI_Poll(1000); assert(!memcmp(sent,"bkcmd=3",7)); complete();
  HMI_Poll(1010); assert(!memcmp(sent,"t0.txt=\"UART OK\"",16));
  HMI_SetNumber(1,"n0",200); HMI_SetNumber(1,"n0",300);
  HMI_Poll(1020); assert(sends==2); complete();
  HMI_Poll(1020); assert(!memcmp(sent,"n0.val=300",10)); complete();
  HMI_Poll(1030); assert(!memcmp(sent,"x0.val=6",8)); complete();
  HMI_Poll(1040); uint32_t before=sends;
  HMI_SetNumber(1,"n0",300); HMI_Poll(1100); assert(sends==before);
  assert(!HMI_SetText(3,"bad;name","x"));
  assert(!HMI_SetText(3,"t1","x\"y"));
  assert(!HMI_SetNumber(16,"n1",3));
  assert(!HMI_SetNumber(1,"other",3));
  assert(!HMI_SetNumber(3,"n1",0xFFFFFFFFU));
  reply(1); reply(0x1A); HMI_Poll(1110);
  assert(hmi.ack_ok==1 && hmi.ack_error==1 && hmi.last_return==0x1A);
  HMI_Poll(5000); assert(sends==before+1); complete(); HMI_Poll(5010);
  assert(!memcmp(sent,"t0.txt=",7)); complete(); HMI_Poll(5020);
  complete(); HMI_Poll(5030); complete();
  HMI_RequestPage(2); HMI_Poll(5040);
  assert(!memcmp(sent,"page page2",10)); complete();
  HMI_Poll(5050); assert(!memcmp(sent,"sendme",6)); complete();
  uint8_t page_reply[]={0x66,2,255,255,255};
  for(uint32_t i=0;i<5;i++){ *rx_target=page_reply[i]; huart1.RxState=HAL_UART_STATE_READY; HAL_UART_RxCpltCallback(&huart1); }
  HMI_Poll(5060);
  assert(hmi.page_valid && hmi.current_page==2 && hmi.page_rx_count==1);
  uint32_t page_sends=hmi.page_tx_count;
  HMI_RequestPage(2); HMI_Poll(5070); assert(hmi.page_tx_count==page_sends);
  HMI_RequestPage(0); HMI_Poll(5080); assert(!memcmp(sent,"page page0",10)); complete();
  puts("PASS: Nextion framing, nonblocking buffer, coalescing, unchanged suppression, validation, replies, refresh");
  return 0;
}



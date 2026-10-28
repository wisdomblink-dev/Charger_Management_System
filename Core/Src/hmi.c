#include "hmi.h"
#include "usart.h"
#include <stdio.h>
#include <string.h>

#define NAME_SIZE 24U
#define COMMAND_SIZE 96U
#define RX_SIZE 128U
#define STARTUP_MS 1000U
#define TX_GAP_MS 10U
#define REFRESH_MS 5000U

typedef struct {
  char name[NAME_SIZE], text[HMI_TEXT_SIZE];
  uint32_t value;
  uint8_t used, is_text, dirty;
} HmiField;
static HmiField fields[HMI_FIELD_COUNT];
volatile HmiDiagnostics hmi;
volatile HmiTest hmi_test = {"UART OK", 123, 6};
static uint8_t tx[COMMAND_SIZE], rx_byte, ring[RX_SIZE];
static volatile uint32_t head, tail, tx_done;
static uint32_t start_ms, last_tx, last_refresh, cursor, setup;
static volatile uint32_t rx_armed;
static uint8_t packet[32];
static uint32_t packet_len, ff_count;

static int NameOK(const char *s)
{
  uint32_t i;
  if (!s || !*s) return 0;
  for (i=0; i<NAME_SIZE; i++) {
    char c=s[i];
    if (!c) return 1;
    if (!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='.')) return 0;
  }
  return 0;
}
static int Prepare(uint32_t slot, const char *name, int text)
{
  if (slot>=HMI_FIELD_COUNT || !NameOK(name)) return 0;
  HmiField *f=&fields[slot];
  if (f->used && (strcmp(f->name,name) || f->is_text != text)) return 0;
  if (!f->used) {
    strcpy(f->name,name); f->is_text=(uint8_t)text; f->used=1; f->dirty=1;
  }
  return 1;
}
int HMI_SetText(uint32_t slot, const char *name, const char *text)
{
  uint32_t n;
  if (!text) { hmi.invalid_values++; return 0; }
  for (n=0; n<HMI_TEXT_SIZE; n++) {
    unsigned char c=(unsigned char)text[n];
    if (!c) break;
    /* Test API accepts printable ASCII without instruction delimiters. */
    if (c<32 || c>126 || c=='"' || c=='\\') { hmi.invalid_values++; return 0; }
  }
  if (n==HMI_TEXT_SIZE || !Prepare(slot,name,1)) { hmi.invalid_values++; return 0; }
  HmiField *f=&fields[slot];
  if (strcmp(f->text,text)) { strcpy(f->text,text); f->dirty=1; }
  return 1;
}
int HMI_SetNumber(uint32_t slot, const char *name, uint32_t value)
{
  if (value>2147483647U || !Prepare(slot,name,0)) { hmi.invalid_values++; return 0; }
  HmiField *f=&fields[slot];
  if (f->value!=value) { f->value=value; f->dirty=1; }
  return 1;
}
void HMI_Init(uint32_t now)
{
  memset(fields,0,sizeof(fields));
  hmi=(HmiDiagnostics){0};
  head=tail=tx_done=0; start_ms=last_tx=last_refresh=now;
  cursor=setup=packet_len=ff_count=0;
  rx_armed=HAL_UART_Receive_IT(&huart1,&rx_byte,1)==HAL_OK;
}
void HMI_Test100ms(void)
{
  char text[HMI_TEXT_SIZE];
  for (uint32_t i=0;i<HMI_TEXT_SIZE;i++) text[i]=hmi_test.text[i];
  text[HMI_TEXT_SIZE-1]=0;
  HMI_SetText(0,"t0",text);
  HMI_SetNumber(1,"n0",hmi_test.number);
  HMI_SetNumber(2,"x0",hmi_test.x_tenths);
}
static void ReceivePoll(void)
{
  /* Only return/status packets are interpreted; no numeric get requests here. */
  for (uint32_t n=0;n<RX_SIZE && tail!=head;n++) {
    uint8_t b=ring[tail]; tail=(tail+1)%RX_SIZE;
    if (packet_len<sizeof(packet)) packet[packet_len++]=b;
    else { packet_len=0; ff_count=0; hmi.rx_overflow++; }
    ff_count=b==0xFF ? ff_count+1 : 0;
    if (ff_count==3) {
      if (packet_len==4) {
        hmi.last_return=packet[0];
        if (packet[0]==1) hmi.ack_ok++;
        else if (packet[0]<=0x24) hmi.ack_error++;
        if (packet[0]==0x88) setup=0;
      }
      packet_len=ff_count=0;
    }
  }
}
void HMI_Poll(uint32_t now)
{
  ReceivePoll();
  /* Rearm after UART overrun/noise has ended the one-byte receive. */
  if (!rx_armed && huart1.RxState==HAL_UART_STATE_READY)
    rx_armed=HAL_UART_Receive_IT(&huart1,&rx_byte,1)==HAL_OK;
  if (tx_done) { tx_done=0; hmi.busy=0; hmi.tx_commands++; }
  if (hmi.busy) {
    if (huart1.gState!=HAL_UART_STATE_READY) return;
    /* A HAL error may have terminated TX without a completion callback. */
    hmi.busy=0; hmi.tx_errors++;
    for(uint32_t i=0;i<HMI_FIELD_COUNT;i++) if(fields[i].used) fields[i].dirty=1;
    setup=0;
  }
  if ((uint32_t)(now-start_ms)<STARTUP_MS || (uint32_t)(now-last_tx)<TX_GAP_MS) return;
  if ((uint32_t)(now-last_refresh)>=REFRESH_MS) {
    last_refresh=now; setup=0;
    for(uint32_t i=0;i<HMI_FIELD_COUNT;i++) if(fields[i].used) fields[i].dirty=1;
  }
  hmi.pending_fields=0;
  for(uint32_t i=0;i<HMI_FIELD_COUNT;i++) hmi.pending_fields+=fields[i].dirty!=0;
  int length=0; uint32_t chosen=HMI_FIELD_COUNT;
  if (!setup) length=snprintf((char*)tx,sizeof(tx),"bkcmd=3");
  else for(uint32_t n=0;n<HMI_FIELD_COUNT;n++) {
    uint32_t i=(cursor+n)%HMI_FIELD_COUNT; HmiField *f=&fields[i];
    if (!f->used || !f->dirty) continue;
    chosen=i;
    length=f->is_text ? snprintf((char*)tx,sizeof(tx),"%s.txt=\"%s\"",f->name,f->text)
                     : snprintf((char*)tx,sizeof(tx),"%s.val=%lu",f->name,(unsigned long)f->value);
    break;
  }
  if (length<=0) return;
  if ((uint32_t)length+3>sizeof(tx)) { hmi.tx_errors++; return; }
  tx[length++]=0xFF; tx[length++]=0xFF; tx[length++]=0xFF;
  hmi.busy=1;
  HAL_StatusTypeDef result=HAL_UART_Transmit_IT(&huart1,tx,(uint16_t)length);
  if (result!=HAL_OK) { hmi.busy=0; if(result!=HAL_BUSY) hmi.tx_errors++; return; }
  last_tx=now;
  if (!setup) setup=1;
  else { fields[chosen].dirty=0; cursor=(chosen+1)%HMI_FIELD_COUNT; }
}
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *uart)
{
  if (uart==&huart1) tx_done=1;
}
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *uart)
{
  if (uart!=&huart1) return;
  uint32_t next=(head+1)%RX_SIZE;
  hmi.rx_bytes++;
  if (next==tail) hmi.rx_overflow++;
  else { ring[head]=rx_byte; head=next; }
  rx_armed=HAL_UART_Receive_IT(&huart1,&rx_byte,1)==HAL_OK;
}
void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
  if (uart!=&huart1) return;
  hmi.uart_errors++;
  rx_armed=0;
}


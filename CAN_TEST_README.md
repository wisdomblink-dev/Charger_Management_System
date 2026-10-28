# 250 kbps Classic CAN 보드 간 테스트

## 설정 및 실행
- STM32G474RE, FDCAN1 normal mode, PA11=RX, PA12=TX.
- PCLK1=170 MHz, ClockDivider=1, Prescaler=34, Seg1=15, Seg2=4, SJW=4.
  170 MHz / 34 / (1+15+4) = 250000 bit/s, 샘플 지점 80%.
- 표준 11비트 ID, 데이터 8바이트, Classic CAN, BRS OFF, 500 ms 주기.
- 자동 재전송은 비활성화: ACK 실패 시 무한 재전송 대신 다음 주기에 다시 시도.
- UART 초기화/출력 없음. 인터럽트 없이 main loop에서 폴링.

1. STM32CubeIDE에서 프로젝트 Refresh 후 Debug 빌드. Core/Src/can_test.c가 빌드에 포함되는지 확인.
2. Core/Src/can_test.c 상단의 기본값으로 보드 A를 빌드/다운로드.
3. 보드 B용으로 can_tx_id=0x102, can_tx_data 첫 바이트=0xB1로 변경 후 빌드/다운로드.
4. 두 보드 모두 Resume 실행. 두 MCU가 실행 중이어야 ACK가 정상 동작한다.
5. A에서는 RX ID=0x102, data[0]=0xB1, B에서는 RX ID=0x101, data[0]=0xA1 확인.

양쪽 펌웨어 로직은 동일하다. can_tx_enabled=0이면 수신 전용이며 CAN 하드웨어는 ACK한다.
1이면 주기 송신+수신. can_tx_id 범위는 0..0x7FF. can_tx_data[0..7]을 자유롭게 바꾼다.
can_tx_period_ms도 변경 가능하다. 모두 volatile 전역이므로 디버거 메모리 쓰기가 지원되면
실행 중 수정 가능하다. 8바이트를 일관되게 수정하려면 송신을 끄고 배열 수정 후 다시 켠다.

## Live Expressions
| 변수 | 의미 / 정상 상태 |
|---|---|
| can_ready / can_init_step | 1 / 3이면 필터 설정 및 Start 완료 (물리 통신 성공 의미는 아님) |
| can_tx_queued | HAL 송신 큐 등록 수. 이것만 증가하면 통신 성공 판정 불가 |
| can_tx_ok | 실제 전송 완료(TXBTO) 수. normal mode에서 상대 ACK를 받은 송신 |
| can_tx_failed | 큐 등록 후 완료 없이 끝난 전송 수 |
| can_rx_count | 수신 프레임 수, 약 500 ms마다 증가 |
| can_rx_id / can_rx_extended | 최신 수신 ID / 확장 ID 여부 (0=표준) |
| can_rx_length / can_rx_data | 최신 DLC / 수신 데이터. 이 테스트에서는 길이 8 |
| can_rx_tick | 최신 수신 시점 HAL tick(ms) |
| can_tx_api_errors / can_rx_api_errors | HAL API 오류 수, 정상 0 |
| can_hal_error | HAL 오류 비트마스크. CAN 물리 오류는 아래 변수도 확인 |
| can_tx_error_count / can_rx_error_count | CAN 오류 카운터, 정상 0 |
| can_bus_off / can_error_passive | 정상 0. Bus-off 발생 시 배선 원인 해결 후 MCU 리셋 |
| can_last_error | 0=오류 없음, 3=ACK 오류. 7=no change는 저장하지 않음 |
| can_rx_fifo_lost | FIFO 유실 플래그 관측 횟수. 실제 유실 프레임 수와 다를 수 있음 |

can_rx_count를 기준으로 최신 프레임 갱신을 확인한다. Live Expressions는 여러 변수를
동시에 원자적으로 읽지 않으므로 순간적으로 이전/다음 프레임 값이 섞일 수 있다.
수신은 표준/확장 데이터 프레임 모두 FIFO0로 받고 remote frame은 거부한다.
실제 FD 프레임 수신 테스트는 이 코드 범위가 아니다.

## 배선 및 실패 점검
- MCU PA12(TX) -> MCP2562FD TXD, 트랜시버 RXD -> MCU PA11(RX).
- CANH끼리, CANL끼리, 두 보드 GND 공통 연결.
- MCP2562FD VDD=5 V, VIO는 MCU I/O 전압(통상 3.3 V), STBY=LOW(normal).
  현재 프로젝트에는 STBY 제어 GPIO 정보가 없어 코드에서 임의의 핀을 구동하지 않는다.
  하드웨어에서 STBY가 LOW인지 직접 확인해야 한다.
- 버스 양 끝에 각 120 ohm, 총 2개. 전원 OFF 상태 CANH-CANL 측정은 약 60 ohm.
- 한 보드가 정지/리셋 상태면 ACK 실패 가능. 두 보드를 실행한 상태로 관찰.
- can_tx_queued만 증가하고 can_tx_ok가 증가하지 않으면 ACK, STBY, 전원,
  TX/RX 연결, CANH/L, 공통 GND, 비트레이트 순으로 확인.
- 기본 테스트 ID/데이터는 충전기 프로토콜과 무관하다. 우선 두 MCU만으로 검증한다.
  250 kbps 수신 성공만으로 충전기 명령/제어 프로토콜 호환까지 보장하지 않는다.

## CubeMX 재생성 및 검증 범위
.ioc에도 nominal timing과 VCP 비활성화를 반영했다. 재생성 후 fdcan.c의
34/15/4/4, Classic/Normal, AutoRetransmission DISABLE 설정을 확인한다.
main.c의 호출은 USER CODE 구역 안에 있고 can_test.c/h는 독립 파일이다.
ARM GCC -fsyntax-only -Wall -Wextra로 main.c/fdcan.c/can_test.c 검사 통과.
전체 IDE 링크 및 실제 보드 송수신/오실로스코프 검증은 아직 수행하지 않았다.

참고: Microchip MCP2562FD 제품 문서 https://www.microchip.com/en-us/product/MCP2562FD
ST HAL 폴링 예제 https://github.com/STMicroelectronics/STM32CubeG4/blob/master/Projects/STM32G474E-EVAL/Examples/FDCAN/FDCAN_Com_polling/Src/main.c

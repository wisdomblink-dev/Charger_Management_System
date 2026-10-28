# Buzzard40 CAN 개발 기준 검토

작성일: 2026-10-28. 상태: 설계 제안, 실제 충전기 설정 확인 전.
펌웨어 동작은 이번 검토에서 변경하지 않음.

## 근거 문서
- ../../buzzard40_20240403_CANprotocol manual_kor.pdf: 20페이지, 본문 rev. Jan-2024.
  p6 Matrix ID/주기, p7-9 Bird 데이터, p13-14 Bird CANopen,
  p15-16 Nest CANopen, p17-19 오류 및 병렬 제어.
- ../../buzzard40_20260818_Safety Installation Manual_kor.pdf: 35페이지, rev. Aug-2026.
  p5 CAN 2.0A, p17-18 Bird 활성화/커넥터, p24 CAN 배선.

## 핵심 판단
두 MCU 간 250 kbps 물리 송수신은 검증되었으나 충전기 통신 모드까지 확인된 것은 아니다.
Matrix 기본 속도는 1 Mbps(p6), CANopen 기본 속도는 250 kbps(p13/15)이다.
속도 및 ID는 변경 가능하므로 실제 장비가 250 kbps라는 이유만으로 CANopen 확정도 불가.
우선 250 kbps Classic CAN/CAN 2.0A/표준 11비트/BRS OFF를 물리 계층 기준으로 유지하고,
실장비 CANopen 사용 여부를 확인한다. 확인되면 CANopen을 제품 프로토콜로 채택하는 것을 권장.
이미 Matrix로 설정된 장비라면 Matrix 프로파일을 사용한다. 두 형식을 섞어서 송신하지 않는다.
충전 제어 주체는 배터리 측 Bird, Nest는 전력 송신 측이며 별도 모니터링 대상으로 구분한다.

## 프로토콜별 기준 (매뉴얼 명시)
| 항목 | Bird CANopen | Bird Matrix |
|---|---|---|
| 기본 속도 | 250 kbps | 1 Mbps |
| 기본 노드 ID | Bird 0x64, Master 0x01 | 메시지 ID로 구분 |
| 명령 | RPDO1 8 bytes / 100 ms | 0x250 / 50 ms |
| 상태 | TPDO1/2 각 8 bytes / 200 ms | 0x1D0, 0x2D0 / 각 50 ms |
| Heartbeat | Bird/Master 각 1 byte / 1000 ms | 별도 HB 대신 주기 메시지 감시 설계 |
| 시간 메시지 | EDS/실장비 확인 | 0x350 / 200 ms |
| 바이트 순서 | LE 명시 | p5 예제는 다중 바이트 값 상위 바이트 우선 |
| 전압 명령 단위 | 1/256 V | 0.1 V |
| 전류 명령 단위 | 1/16 A | 0.1 A |
| 전류 측정 단위 | 1/256 A | 0.1 A |
| 전력 측정 단위 | 1/16 W | 0.1 W |

주의: CANopen object index 0x4200 등은 CAN 프레임 ID가 아니다.
매뉴얼에 실제 PDO COB-ID/통신 객체 설정이 충분히 명시되지 않았다.
표준 기본값을 그대로 장비의 확정 COB-ID로 가정하지 말고 EDS 및 실장비 캡처로 확정한다.
EDS에는 PDO 매핑/COB-ID/전송 조건, heartbeat consumer/producer 설정을 확인한다.
NMT 기동 순서, watchdog 실제 시간, 통신 단절 후 출력 상태, 재기동 조건도 제조사 확인 항목이다.

## CANopen Bird 데이터 (p14, EDS 대조 후 구현)
RPDO1의 표 순서 기준 예상 8바이트 구성:
byte0 Enable, byte1 Reset, byte2 Mode, byte3-4 Voltage uint16 LE,
byte5-6 Current uint16 LE, byte7 Run. 최종 오프셋은 EDS로 확정.
TPDO1: Current u16 LE /256 A, Voltage u16 LE /256 V,
AvailableCurrent u16 LE /16 A, OutputStatus u16 LE(상위 nibble 상태).
TPDO2: Fault u16 LE, Warning u8, State u8, Alignment u8,
ThermalUsage u8, Power u16 LE /16 W.
Enable/Run/Reset를 독립 값으로 취급하고 Reset은 정상 루프에서 지속 1로 보내지 않는다.

## 소프트웨어 구조 제안
1. can_port.c/h: HAL 초기화/필터/송수신/오류 및 bus-off 관리.
   비차단 TX, 수신 인터럽트에서 RAM 큐에 복사하고 main에서 해석.
   현재 3프레임 FIFO 폴링 코드는 벤치 확인용으로 보존.
2. buzzard_protocol.c/h: CANopen 또는 Matrix 프레임 인코딩/디코딩.
   ID, DLC, 표준/확장, 데이터 프레임 여부 검증 후 상태 갱신.
   비트필드 구조체 직접 캐스팅 대신 명시적 read/write_u16_le/be 함수 사용.
3. charger_control.c/h: DISABLED / WAIT_COMM / READY / CHARGING / FAULT / COMM_LOST.
   통신 준비, 충전기 상태 및 외부 충전 허가를 확인한 뒤 Enable/Run 전이.
4. charger_debug: ID별 마지막 데이터/수신 횟수/수신 시각/age, 해석한 전압·전류·상태,
   명령 목표값, TX 완료 수, 큐 유실 수, TEC/REC/LEC, bus-off 횟수를 volatile로 제공.

설정은 프로토콜, bitrate, Bird/Master node ID, COB-ID, 주기, timeout,
전압/전류 제한을 한 곳에서 관리한다. 초기 제품은 대상 장비 프로파일을 빌드 시 선택한다.
물리량은 내부 고정소수점 mV/mA 또는 명확한 단위의 정수로 보관하고 변환 시
32비트 이상의 중간값, 반올림 및 범위 검사를 사용한다. 예약 바이트는 0.

## 시간/오류 정책 제안 (장비 사양과 구분)
- CANopen 명령 100 ms, HB 1000 ms, 수신 예상 200 ms는 매뉴얼 기준.
- 초기 감시값 제안: TPDO stale 1000 ms, HB timeout 3000 ms.
  이 값들은 제조사 watchdog 값이 아니며 실측과 시스템 요구사항으로 확정한다.
- 명령 스케줄은 delay 없이 tick deadline 기준. 실제 송신 간격/최대 지연 측정.
- 오래된 전압/전류 명령이 TX 큐에 누적되지 않도록 최신 명령 중심으로 관리.
- 자동 재전송 여부는 현 테스트 DISABLE에서 제품 설계 시 재검토.
  활성화한다면 오래된 요청 취소/만료 정책과 bus-off 복구를 함께 구현한다.
- 통신 단절 시 Run/Enable 요청 해제, 장애 래치, 복구 후 자동 충전 재개 금지 제안.
  버스 단절 상태에서는 정지 명령 전달 자체가 불가능하므로 장비 watchdog 동작을 별도 확인.
- ACK 성공은 CAN 수신 확인일 뿐 해당 명령 실행 성공은 아님. 상태 메시지로 전이 확인.
- Fault 1031(Bird)/1137(Nest)은 CAN 주기 불준수/단선 관련(p17-18).
  fault 번호는 단순 비트마스크로 해석하지 않는다.

## 다음 개발/검증 순서
1. 충전기 연결 전 임의 0x101 테스트 송신 비활성화. 정상 수신 모드는 ACK는 발생한다.
   완전히 수동적인 관측이 필요하면 bus monitoring 모드를 별도 사용한다.
2. Bird/Nest 연결 대상, 설정 모드, 펌웨어 버전 확인. ID/DLC/data/timestamp를
   여러 ID별 RAM 링버퍼에 저장해 Live Expressions로 확인. 최신 1프레임 변수만으로 판정하지 않음.
3. 250 kbps에서 부팅 및 주기 프레임 캡처. 무수신만으로 고장 판정하지 말고
   ENABLE IN, 종단, 실제 속도/모드, 기동 조건 확인. 필요 시 제어 송신 없이 1 Mbps도 확인.
4. 제조사 EDS/COB-ID/timeout 확보 후 상태 디코더 먼저 검증.
5. Enable=0, Run=0의 유효 명령 주기 유지 및 HB/NMT 동작 확인.
6. 장비 요구 전압/전류 한계가 확정된 시험 조건에서 READY/CHARGING/STOP 검증.
7. 케이블 단절, master 정지, 전원 재인가, fault, bus-off 후 자동 재개 여부 검증.
   예전 500 ms 시험 주기를 충전 제어 명령 주기로 그대로 사용하지 않음.

## 설치 기준 확인
매뉴얼 p17: Bird ENABLE IN은 별도 하드웨어 활성화 입력. CAN Enable과 동일하지 않음.
p17-18: CAN+ 핀1, CAN- 핀2, 종단 선택 핀3, CAN 0V 핀4, Shield 핀5.
p24: 버스 끝 장비만 핀2-3 연결하여 내장 120 ohm 사용, 케이블 최대 10 m 안내.
MCU 2대+충전기 연결 시 종단저항 3개가 되지 않도록 구성한다.
현재 MCU 보드가 비절연이면 CAN 기준 전위 및 실장비 절연 구성을 점검한다.

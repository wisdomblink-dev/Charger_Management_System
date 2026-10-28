# Nest 수신 상태 구조체

## 근거와 현재 장비 설정
원본: ../../buzzard40_20240403_CANprotocol manual_kor.pdf
p15: Nest TPDO1 6 bytes/200 ms, heartbeat 1 byte/1000 ms.
p16: Power Usage uint16 LE (1/16 W), Fault uint16 LE,
Warning uint8, State uint8 (0 Waiting / 1 Ready / 2 Charging / 3 Fault).
p18: Nest fault 번호/분류, p19: Nest warning 51/52/53.
실장비 관측: 1 Mbps, 표준 ID 0x1E4/6 bytes/200 ms, 0x764/1 byte/약 1초.
코드의 COB-ID는 이 장비에 대한 관측값이며 다른 장비에 무조건 적용하지 않는다.
매뉴얼 기본 baudrate=250 kbps와 실제 설정=1 Mbps를 구분한다.
EDS는 아직 확보하지 않았으므로 송신/설정 변경/PDO 재매핑은 구현하지 않았다.

## Live Expressions
charger 하나를 추가하고 하위 구조체를 펼친다.
- status.power_w: Power Usage(W), status.power_raw: 1/16 W 원시값.
- status.power_mw: 반올림한 mW. Nest 전력 사용량이며 Bird 배터리 전력이 아님.
- status.state: 장비 상태 enum, state_raw: 장비 원시값.
- status.nmt: CANopen 네트워크 상태 enum, nmt_raw: 원시값.
  Operational=5는 CANopen 상태이며 충전 중이라는 의미가 아니다.
- status.valid / alarm.valid: 수신/해석 이력이 있는지. timeout 시 마지막 값 보존.
- alarm.fault_code / warning_code: 원본 숫자 코드. 비트마스크가 아님.
- alarm.fault_active / warning_active: 마지막 보고값의 발생 여부.
- alarm.fault_known / warning_known: 매뉴얼 등재 여부.
- alarm.fault_class: 없음/Resettable/Service/Reset-or-Service/미등재.
- alarm.fault_text / warning_text: 영문 설명 문자열 포인터.
  디버거 문자열 표시가 제한되면 숫자 코드와 enum으로 확인한다.
- rx.status / rx.heartbeat: NEVER/FRESH/TIMEOUT, count, last_ms, period_ms,
  age_ms 및 원본 데이터. timeout 시 과거 상태를 현재 상태로 사용하지 않는다.
- communication_ok: 두 스트림 fresh + NMT Operational + CAN ready + bus-off 아님.
  이는 충전 허가나 장비 무고장을 뜻하지 않는다.
- can: ready/init_step/hal_error/bitrate, TEC/REC/last_error/error_passive/bus_off,
  bus_off_count/rx_count/rx_api_errors/fifo_lost/slot_overflow.
  CAN 진단은 100 ms 주기로 복사. bus_off_count는 관측한 진입 횟수.
- invalid_frames: 대상 ID에 대해 표준 데이터/Classic/길이 검증 실패.
- ignored_frames: 대상 외 ID. 기존 can_rx_slots/can_rx_log에는 계속 기록.

## 수신 상태 감시
스케줄러 10 ms 작업에서 Charger_Monitor를 호출한다.
TPDO timeout=1000 ms, HB timeout=3000 ms는 로컬 감시 정책이다.
제조사 watchdog 사양이 아니며 기동/정지/전원 시험으로 조정한다.
미수신은 NEVER, 수신 후 만료는 TIMEOUT으로 구분한다.
Heartbeat boot(0) 수신 시 이전 status/alarm valid를 해제하고 새 TPDO를 기다린다.
명시적 CANopen 전체 스택이나 NMT master, reset 송신은 포함하지 않는다.

## 첨부 데이터 예제
Heartbeat: 05 -> Operational.
TPDO: 15 01 00 00 00 01 (16진수)
Power = 0x0115 / 16 = 17.3125 W; Fault=0; Warning=0; State=Ready.
첫 바이트 변동은 전력값 하위 바이트 변화다. 수신값 자체가 정확한 실제 전력인지는
장비 계측과 대조해야 하며 Live Expressions는 다중 필드를 원자적으로 읽지 않는다.

## 구현 및 검증
Core/Inc/charger.h: 관리 구조체 및 장비/timeout 상수.
Core/Src/charger.c: 매뉴얼 기반 디코더/경고표/수신 timeout 감시.
can_test.c: 수신 시 디코더 호출, CAN 진단 복사. 기존 수신 관측 변수 유지.
main.c: 10 ms 감시 작업 연결. ISR에서 파싱하지 않는다.
IDE Refresh 후 새 charger.c를 포함해 빌드/다운로드한다.
34개 소스 ARM GCC 컴파일 및 ELF 링크 통과.
MSVC /W4 /WX로 tests/charger_test.c 실행 통과:
첨부 예제 변환, 잘못된 DLC/확장/remote/FD 거부, fault 1137/warning 51,
미등재 코드, timeout/회복, boot 무효화, tick wrap.
실제 보드 재다운로드 후 charger 표시와 단선 감시 검증 필요.

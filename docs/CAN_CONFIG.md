# CAN 속도 설정 (CubeMX 재생성 대응)

이후 CAN 비트 타이밍의 기준은 Core/Inc/can_config.h 이다.
APP_CAN_BITRATE_BPS 기본값 1000000U. 사용자는 수정 후 빌드/다운로드한다.
170 MHz 기준 예:
- 1000000U: prescaler 10, 1 Mbps
- 500000U: prescaler 20, 500 kbps
- 250000U: prescaler 40, 250 kbps
세 경우 Seg1=13, Seg2=3, SJW=3, 17 TQ/bit, sample point 약 82.35%.
다른 속도는 클록과 정확히 나누어지는 조합인지 확인한다.
필요하면 같은 헤더의 SEG1/SEG2/SJW 매크로도 수정한다.

초기화 순서:
1. CubeMX MX_FDCAN1_Init (초기화 상태이며 아직 통신 시작 안 함)
2. USER CODE의 CAN_Test_Init
3. 실제 kernel clock 조회 및 타이밍 검증
4. INIT/READY 상태에서 앱 설정으로 HAL_FDCAN_Init (DeInit/클록 및 핀 해제 없음)
5. 수신 필터 설정 -> HAL_FDCAN_Start

fdcan.c/.ioc는 이번 변경에서 수정하지 않았다. CubeMX 화면의 속도와 최종 앱 적용
속도가 다를 수 있다. 앱 통신이 시작되는 시점에는 can_config.h 설정을 적용한다.
Classic/Normal, ClockDivider DIV1, 재전송 비활성화 및 현재 수신 필터 구성도 강제한다.
사용자 코드 파일과 main USER CODE 호출이 보존되어야 한다.
CubeMX 초기화 자체가 실패하여 Error_Handler로 들어가면 앱 설정까지 도달할 수 없다.
현재 사용하는 단일 FDCAN1 전용. G4는 clock divider가 공유되므로 다른 FDCAN 추가 시
초기화 순서와 공통 클록 관리를 다시 설계해야 한다. 실행 중 재초기화 API가 아니다.

Live Expressions:
- charger.can.ready=1, init_step=3: 최종 시작 완료 (기존 완료값 유지).
- init_step=10: 앱 비트 타이밍 적용 단계에서 실패.
- config_error=0: 앱 설정 오류 없음.
- config_error=1: 클록/분주 범위/정확한 속도 조합 불가.
- config_error=2: 이전 DeInit 경로에서 사용한 예약값 (현재 사용하지 않음).
- config_error=3: HAL Init 실패, hal_error도 확인.
- config_error=4: NBTP/CKDIV 실제 레지스터가 요청 설정과 불일치.
- poll_count: main의 CAN 수신 폴링 진입 횟수.
- nbtp/ckdiv/cccr/rx_fifo_status: 실제 레지스터 스냅샷.
- rx_pin_high: PA11(RX)의 점검 시점 논리 레벨. 순간 표본이므로 트래픽 증명은 아님.
- kernel_clock_hz=170000000, nominal_prescaler=10, bitrate=1000000: 현 기본 설정.
- bitrate는 설정된 RCC 주파수 기반 계산값이며 외부 계측값이 아니다.

검증: 1M/500k/250k 분주 계산 및 0/불일치 클록 거부 단위 테스트 통과.
기존 charger 디코더 테스트 통과, ARM 전체 컴파일/링크 통과.
실제 보드에서 재다운로드 후 수신 재개 확인 필요.


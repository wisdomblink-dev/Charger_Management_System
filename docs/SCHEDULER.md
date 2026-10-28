# TIM6 협력형 스케줄러

TIM6 입력 170 MHz / (169+1) / (999+1) = 1000 Hz.
TIM6 -> HAL_TIM_IRQHandler -> HAL_TIM_PeriodElapsedCallback -> Scheduler_TickISR.
ISR은 scheduler_ms만 증가한다. 모든 작업은 main 문맥에서 실행한다.
HAL의 SysTick 시간 기준은 유지하며 앱과 CAN 테스트는 Scheduler_NowMs를 사용한다.

## 수정 위치
- Core/Inc/scheduler.h: 작업 ID/API/상태 정의.
- Core/Src/scheduler.c: 5/10/100 ms 작업 테이블 및 실행.
- main.c USER CODE 0: App_Inputs5ms/App_Monitor10ms/App_Display100ms.
  현재 이 함수들은 비어 있다. 입력 핀/디스플레이 프로토콜 확정 후 구현한다.
- main loop: CAN_Test_Poll() 후 Scheduler_Run(). CAN 수신은 기존 폴링을 유지한다.
- CAN 테스트 기본 500 ms 송신과 100 ms 상태 확인도 TIM6 시간 기준으로 변경했다.

작업은 짧고 비차단으로 작성한다. HAL_Delay, 긴 busy wait, blocking UART 송신을 넣지 않는다.
한 작업이 지연되면 다른 작업도 지연된다. 필요 시 UART IT/DMA 및 CAN RX 큐를 추가한다.
TIM6 초기 update flag를 지우고 시작하며 HAL 시작 반환값을 검사한다.
디버깅 halt 중 TIM6는 freeze한다. halt 시간은 scheduler_ms에 포함되지 않는다.

## Live Expressions
- scheduler_ms: 실행 중 1 ms마다 증가.
- scheduler_tasks[0]: 입력 작업, 5 ms (약 200회/초).
- scheduler_tasks[1]: 통신 감시 작업, 10 ms (약 100회/초).
- scheduler_tasks[2]: 화면 작업, 100 ms (약 10회/초).
- 각 항목 runs: callback 실행 횟수. 현재 빈 callback도 호출 횟수 확인 가능.
- skipped: main이 늦어서 실행하지 않은 과거 주기 수.
- max_lateness_ms: 실행 예정 시점 대비 최대 지연.

다음 주기는 이전 release 기준으로 계산해 누적 드리프트를 피한다.
밀린 작업은 한 번만 실행하고 과거 release는 건너뛴다. 작업 간 우선순위는 테이블 순서다.
32비트 unsigned 차이로 카운터 wrap을 처리한다. 두 Run 사이 간격은 2^32 ms 미만이어야 한다.
인터럽트를 1 ms 이상 막으면 하드웨어 update 이벤트가 합쳐져 실제 시간이 누락될 수 있다.
Init/Register는 TIM6 시작 전에 수행한다. 작업을 추가하면 enum 및 periods 배열을 함께 확장한다.

## 재생성/검증
CubeMX 재생성으로 복원된 미사용 BSP COM 초기화를 제거하고 VCP=false를 설정했다.
스케줄러 호출/타이머 callback은 USER CODE 영역에 있다.
CubeIDE Refresh 후 Build로 새 scheduler.c를 빌드 목록에 반영한다.
생성된 Debug/subdir.mk는 수동 수정하지 않았다.
변경 파일 ARM GCC -Wall -Wextra -Werror 구문 검사 통과.
현재 프로젝트 33개 소스를 ARM GCC로 별도 컴파일하고 ELF 링크까지 통과했다.
실제 1 ms 주기 및 보드 CAN 회귀 검증은 다운로드 후 확인해야 한다.

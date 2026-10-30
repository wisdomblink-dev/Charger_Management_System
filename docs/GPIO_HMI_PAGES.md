# GPIO 충전 모드 및 Nextion 페이지

## 동작
PC2(WLS), PC3(WLD)는 pull-up / active low. LOW=선택, HIGH=미선택. GPIOC IDR 한 번 읽기로 동시 표본.
5 ms 스케줄 작업에서 입력 쌍이 30 ms 안정되면 확정한다.
WLS=0/WLD=1 -> page0 (무선)
WLS=1/WLD=0 -> page1 (유선충전기 선택)
WLS=1/WLD=1 -> page2 (선택 없음, 정상 상태)
WLS=0/WLD=0 -> 입력 충돌. 기존 목표 화면 유지, 오류만 저장.
전원 투입부터 둘 다 Low이면 MCU는 페이지를 강제 선택하지 않고 HMI 부팅 화면을 유지한다.
충돌이 해제되면 현재 입력에 맞는 화면으로 자동 복귀한다. 에러는 아직 화면으로 송신하지 않음.

## 사용자가 Nextion Editor에서 할 일
1. 페이지 이름 page0, page1, page2 유지. 현재 Page 목록 ID 0,1,2 대응.
2. Program.s에서 첫 page 명령 전에 baud=115200 설정하거나, 현재 정상 통신을
   확인한 페이지 이벤트의 baud=115200 설정을 유지. 다른 이벤트에서 속도를 바꾸지 않음.
3. 각 페이지 Postinitialize Event에 sendme 한 줄 추가.
   이는 UART로 현재 페이지 번호를 알려준다. 수동 page 이동 루프는 추가하지 않는다.
4. page0: 무선 화면 디자인. page1: "유선충전기가 선택됐습니다."
   page2: 선택 없음 안내. 둘 다 High(미선택)를 고장으로 표시하지 않는다.
5. 컴파일 후 실제 디스플레이에 업데이트한 TFT 다운로드.

현재 t0/n0/x0 테스트 함수 호출은 중단했다. 기존 컴포넌트는 지워도 된다.
실제 Nest 데이터를 새 컴포넌트에 연결하는 작업은 이름/레이아웃 확정 후 별도 구현.
지금 펌웨어가 하는 일은 페이지 선택과 페이지 응답 감시이며 텍스트/경고 출력은 하지 않는다.
PC4 TX -> Nextion RX, PC5 RX <- Nextion TX, GND 공통 (USART1 swap 해제 상태).
GPIO는 CubeMX의 PULLUP 설정. 외부 입력은 선택 시 LOW로 구동한다.
풀업 입력을 개방하면 미선택이다.

## 페이지 명령/동기화
비동기 UART 공용 송신기에서 page 명령도 처리한다. 전송 중 버퍼는 유지.
모드가 바뀌면 page pageN 전송. 정상 확인 이후 동일 page 명령 반복하지 않음.
1초마다 sendme로 확인. 목표와 다르거나 응답이 만료되면 1초 간격으로 page 재시도.
각 페이지 이벤트가 sendme를 보내면 더 빠르게 current_page가 갱신된다.
관측한 페이지 번호와 요청한 페이지는 구분하며 응답 3초 만료 시 page_valid=0.
MCU가 모드 기반으로 페이지를 제어하므로 수동 페이지 이동은 원래 모드 화면으로 복귀된다.
향후 상세 진단 페이지 추가 시 자동/사용자 탐색 정책을 확장한다.

## Live Expressions
charge_mode.raw_wls/raw_wld: 즉시 입력값.
charge_mode.valid: 최초 디바운스 완료.
charge_mode.mode: MODE_NONE/WIRELESS/WIRED/CONFLICT (0/1/2/3).
charge_mode.stable_wls/stable_wld: 디바운스 확정 선택 상태 (1=선택, LOW 인식).
charge_mode.input_conflict: 현재 둘 다 선택(둘 다 LOW) 여부.
charge_mode.conflict_count: 충돌 진입 횟수.
charge_mode.transitions: 최초 확정 및 모드 변경 횟수.
hmi.desired_page: 목표 ID. 최초 미선택은 0xFFFFFFFF.
hmi.current_page: HMI가 실제 보고한 ID. 최초 미수신은 0xFFFFFFFF.
hmi.page_valid/page_rx_count/page_age_ms/page_tx_count: 응답 및 페이지 명령 진단.

## 검증
입력 네 조합, 디바운스 바운스, 충돌 시 유지/해제 복귀, 초기 충돌,
tick wrap 단위 테스트 통과. HMI 기존 테스트 및 페이지 전송/응답/동일 페이지
중복 억제 테스트 통과. 실제 보드 GPIO/Nextion 전환 검증은 다운로드 후 수행.
기존 CAN 및 TIM6 설정은 유지. 호출은 main USER CODE에 배치했다.

극성은 Core/Inc/charge_mode.h의 CHARGE_MODE_ACTIVE_LOW=1로 관리.


## 최신 정책 변경
시간 제약에 따라 PC2/PC3 둘 다 LOW도 MODE_NONE으로 처리한다.
둘 다 HIGH와 둘 다 LOW 모두 page2(장치 선택 안 됨)로 전환한다.
한쪽만 LOW이면 기존 무선 page0 / 유선 page1 선택을 유지한다.
input_conflict는 현재 정책에서는 0이며 충돌 횟수를 증가시키지 않는다.
30 ms 디바운스 유지. 위 문서의 이전 충돌 처리 설명보다 이 정책이 우선한다.

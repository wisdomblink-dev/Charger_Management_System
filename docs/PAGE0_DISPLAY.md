# Page0 영문 정보 표시

Nextion 준비:
page0에 모두 Text 타입으로 만들고 objname을 아래와 정확히 맞춘다.
- tEquip: Equipment status, txt_maxl >=32
- tPower: Power, txt_maxl >=24
- tCan: CAN Status, txt_maxl >=32
- tError: Error, txt_maxl=255. 여러 메시지가 함께 표시될 공간과 줄바꿈 설정(isbr)을 확보.
화면 크기/폰트에 따라 충분한 높이를 주어 긴 메시지가 잘리지 않도록 한다.
공통: 올바른 영문 폰트 지정, 초기 txt는 --. vscope=local 가능.
페이지 이름은 page0/page1/page2 유지. 모든 페이지 Postinitialize에 sendme.
115200 bps 설정 유지. MCU UART swap 해제, PC4 TX / PC5 RX.
컴파일한 TFT를 실제 HMI에 다운로드하고 MCU도 새 펌웨어 다운로드.
page1/page2에는 위 Text들을 만들 필요 없음. 기존 로컬 시험용 t0/n0/x0는 불필요.
HMI 이벤트/타이머에서 tEquip 등의 값을 지속적으로 덮어쓰지 않도록 한다.

표시 정책:
Equipment: WAITING / READY TO CHARGE / CHARGING / DEVICE FAULT.
통신 또는 상태가 유효하지 않으면 STATUS UNAVAILABLE.
Power: Nest가 보고한 Power Usage를 kW 소수 1자리로 반올림 (600 W -> 0.6 kW).
통신이 정상 Operational이고 status가 fresh인 경우만 숫자, 그 외 -- kW.
14~28 W는 0.0 kW. 이는 표시 반올림이며 원본 보정이 아님.
라벨은 Nest Power (kW) 또는 Nest Reported Power로 배터리 충전 전력과 구분.
CAN: CAN ONLINE / WAITING FOR DATA / COMMUNICATION LOST / BUS OFF /
ERROR PASSIVE / CAN INIT FAILED / CAN DRIVER ERROR / PRE-OPERATIONAL /
NODE STOPPED / NODE BOOTING / UNKNOWN NODE STATE.
Error: INPUT CONFLICT: WIRELESS AND WIRED, CAN 초기화/버스오프/패시브/드라이버 오류,
STATUS MESSAGE TIMEOUT, HEARTBEAT TIMEOUT, Nest fault/warning 설명.
여러 항목은 ' | '로 연결하며 코드 숫자는 화면에 표시하지 않는다.
미등재 오류는 UNDOCUMENTED FAULT/WARNING 메시지를 표시 (원본코드는 charger에 보존).
아직 장비 상태를 받지 못했다면 DEVICE STATUS UNAVAILABLE, 유효 수신 및 이상 없으면 NO ERRORS.
과거 timeout 이전의 Fault/Warning은 현재 장비 오류인 것처럼 표시하지 않는다.

입력 충돌 시 이전 페이지 유지 정책 유지. 충돌이 page0에서 발생하면 tError에 표시.
page1/2에서 충돌하면 charge_mode에는 기록되지만 현재는 해당 페이지에 에러 표시를 안 한다.
추후 에러 UI를 그 페이지에도 추가하려면 별도로 연결한다.

변경: display.c/h에서 100 ms 표시 데이터 생성, main 작업 연결.
HMI text 슬롯은 page0에 바인딩하고 page0 응답 확인 후에만 전송한다.
복귀/페이지 로드 후 다시 최신값 전송, 동일값은 억제하고 주기 재동기화 유지.
HMI_TEXT_SIZE=256, COMMAND_SIZE=320으로 확장하여 설명 메시지를 수용.
실제 페이지 전환은 GPIO 모드가 관리하며 값 갱신 때문에 페이지를 강제 변경하지 않는다.

검증: 영문 메시지, kW 반올림, 미수신/timeout 값 숨김, 다중 경고, 페이지 바인딩
단위 테스트 및 기존 HMI 송수신 테스트 통과. ARM 전체 컴파일/링크 통과.
실제 레이아웃의 글자 잘림/줄바꿈은 TFT 다운로드 후 확인 필요.

입력 극성 갱신: PC2/PC3 LOW=선택. 입력 충돌은 둘 다 LOW, 둘 다 HIGH는 정상 미선택.


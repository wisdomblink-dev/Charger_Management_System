# Nextion UART 테스트

## HMI 준비
- USART1: PC4 TX -> Nextion RX, PC5 RX <- Nextion TX, GND 공통.
- 현재 MCU 설정 115200 bps / 8N1. HMI의 전원 투입 시 baud도 115200으로 맞춘다.
  Nextion 기본 baud는 9600일 수 있다. 본 코드는 baud 자동 탐색/변경을 하지 않는다.
- 실제 HMI 모델의 전원/신호 전압 사양에 맞춰 연결한다.
- 현재 표시 페이지에 t0(Text), n0(Number), x0(Xfloat)를 만든다.
- x0.vvs1=1 (소수점 한 자리), vvs0는 필요한 정수 자리수를 확보한다.
  이는 HMI Editor 설정이며 MCU는 x0.val에 정수를 보낸다.
- t0 글꼴/크기와 txt_maxl은 UART OK(7글자)를 표시할 수 있어야 한다.

## 첫 시험
CubeIDE Refresh, Build, Debug 다운로드 후 Resume.
시작 후 약 1초가 지나면:
- t0: UART OK
- n0: 123
- x0: 0.6 (정수 6 전송 + HMI 소수 1자리 설정)
Live Expressions의 hmi_test.text / number / x_tenths를 바꾸면 100 ms 작업에서 반영한다.
text는 최대 47글자 ASCII 테스트 문자열이다. 따옴표/역슬래시/제어문자는 거부한다.
배열 편집 시 마지막 NULL을 유지한다. 한국어 출력은 폰트/문자 인코딩 설계 후 추가한다.
전력 연결은 이번 테스트에 포함하지 않았다. 이후 x0를 kW 소수 1자리로 쓸 경우
x_tenths = (power_mw + 50000) / 100000 으로 변환한다 (600 W -> 6 -> 0.6 kW).
단위 kW는 HMI 별도 고정 라벨로 표시한다. 현재 숫자는 UART 시험값이다.

## 진단
hmi.tx_commands: UART 전송 완료 횟수. 패널 표시 성공과 다름.
hmi.ack_ok: 패널이 보낸 명령 성공 응답 수.
hmi.ack_error / last_return: 패널 오류 응답 수/마지막 return code.
  0x1A는 컴포넌트/속성 이름 등, 실제 코드는 Nextion instruction set 참조.
hmi.rx_bytes: 수신 바이트 수. TX만 연결하면 ack 관련 값은 증가하지 않는다.
hmi.tx_errors / uart_errors / rx_overflow / invalid_values: 전송/수신/입력 오류.
hmi.busy / pending_fields: 송신 진행 중/변경 대기 항목 수 (진단 스냅샷).
UART ack는 합계 진단으로만 사용한다. 특정 필드별 성공 확인/get 읽기 검증은 미구현.
터치 이벤트를 애플리케이션에 전달하는 기능도 아직 없다.

## 항목 추가 및 최적화
Core/Inc/hmi.h, Core/Src/hmi.c.
HMI_SetText(slot, "t0", "TEXT"); HMI_SetNumber(slot, "n0", value);
현재 slot 0=t0, 1=n0, 2=x0; 3..15에 추가 가능. 최대 항목 수는 HMI_FIELD_COUNT.
같은 슬롯에는 이름/타입을 유지한다. 이름 최대 23글자, page0.t0 형태도 지원한다.
숫자는 현재 0..2147483647. 음수/한글은 미지원.
사용자는 main 문맥의 100 ms 표시 작업에서 값을 갱신한다.
- 바뀐 값만 dirty 처리; 큐에 과거 값을 누적하지 않고 최신값으로 병합.
- 라운드로빈 선택, 최대 10 ms마다 명령 하나 전송.
- HAL_UART_Transmit_IT, 고정 송신 버퍼. 전송 완료 전 버퍼 재사용하지 않음.
- 각 명령에 FF FF FF 부착. bkcmd=3으로 반환 코드 활성화.
- HMI 부팅 대기 1초, 5초마다 설정 및 값 재전송. 늦은 화면 부팅/페이지 복귀 대응.
- RX ISR은 1바이트를 링버퍼에 저장. main에서 응답 프레임 처리.
- USART1을 다른 코드에서 동시에 사용하지 않는다. baud/핀 초기화는 CubeMX 소유.
- UART callback은 hmi.c에 있고 USART1 핸들만 처리. 향후 다른 UART 사용 시 분기 확장.
- 고빈도 대량 전송이 필요하면 같은 setter 구조를 유지하고 TX DMA/RX DMA로 전환 가능.
  현재 3개 항목 테스트에서 DMA 설정은 추가하지 않았다.
- main USER CODE에서 Init/Poll 및 100 ms 작업 연결. CAN 코드는 수정하지 않음.

## 검증
36개 소스 ARM GCC 컴파일 및 ELF 링크 통과.
tests/hmi_test.c 모의 HAL 테스트 실행 통과:
FF 종결자, 비동기 버퍼 보존, 최신값 병합, 동일값 미전송,
이름/문자/숫자 범위 검사, 성공/오류 응답, 5초 재전송.
실제 HMI 전원/baud/표시는 보드 다운로드 후 확인 필요.

참고: https://nextion.ca/nis/ (Nextion Instruction Set)

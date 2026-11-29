# GPT Desk Meter

Windows PC에서 USB로 받은 GPT·Codex 사용량을 Arduino Nano 33 BLE와 작은 OLED에 표시합니다. 한도별 잔여 비율을 숫자와 막대로 보여주고, 리셋까지 남은 시간을 표시합니다. 자동 연동 없이도 시리얼 모니터에서 데모를 실행할 수 있습니다.

## 준비와 배선

이 스케치는 **Arduino Nano 33 BLE**와 **128×64 I²C OLED**용입니다. 화면 컨트롤러 기본값은 **SSD1306**입니다. 실제 모듈이 **SH1106**이면 스케치 상단의 `GPT_DESK_METER_SH1106`을 `1`로 바꿉니다. I²C 주소 `0x3C`와 `0x3D`는 부팅할 때 자동으로 탐색합니다. 주소만으로 화면 컨트롤러는 식별할 수 없으므로 제품 사양을 확인하세요.

USB를 뽑은 상태에서 연결합니다. 아래 배선은 모듈이 **3.3V 전원과 I²C 신호를 지원**할 때 적용합니다. 모듈에 인쇄된 핀 이름을 기준으로 연결하세요.

| OLED | Nano 33 BLE |
| --- | --- |
| GND | GND |
| VCC | 3V3 |
| SDA | A4 |
| SCL | A5 |

## 업로드와 화면 확인

1. Arduino IDE 2의 **보드 매니저**에서 **Arduino Mbed OS Nano Boards**를 설치합니다.
2. **라이브러리 매니저**에서 **U8g2**를 설치합니다.
3. USB 데이터 케이블을 연결하고 [GPTDeskMeter.ino](firmware/GPTDeskMeter/GPTDeskMeter.ino)를 엽니다. **Arduino Nano 33 BLE**와 연결된 **COM 포트**를 고른 뒤 **업로드(→)**를 누릅니다. IDE에서 보드 이름이 Rev2로 따로 표시되면 갖고 있는 보드에 맞춰 선택합니다.
4. OLED에 `AWAITING PC`가 뜨면 **시리얼 모니터**를 열고 **115200 baud**, **새 줄(Newline)**을 선택합니다. `DEMO`를 전송하면 예시 잔여량 `72%`와 `41%`, 리셋 카운트다운이 표시됩니다.
5. `STATUS`를 보내면 OLED 주소와 현재 데이터 상태를 확인할 수 있습니다. `OLED=NONE`이 나오면 USB를 뽑고 모듈 전압 사양과 SDA/SCL 배선을 확인합니다. `CLEAR`를 보내면 대기 화면으로 돌아갑니다.

## PC에서 실제 사용량 보내기

실제 계정의 사용량은 PC 프로그램이 읽어서 보내야 합니다. 이 프로젝트에는 보드 펌웨어와 시리얼 규격이 들어 있습니다. Windows 프로그램을 연결할 때는 IDE 시리얼 모니터를 닫아 COM 포트를 비워 두세요.

PC는 **115200 baud**로 아래 형식의 ASCII 한 줄을 보냅니다. 줄 끝은 LF 또는 CRLF입니다.

```text
Q1,첫째_한도_분,잔여_퍼센트,리셋까지_초,둘째_한도_분,잔여_퍼센트,리셋까지_초
Q1,300,72,5060,10080,41,258600
```

- **한도 길이**는 1부터 44,640까지의 분 단위 정수입니다. `300`은 `5H`, `10080`은 `WEEK`로 표시합니다.
- **잔여 비율**은 0부터 100까지의 정수입니다. 조회 결과가 사용한 비율이면 PC에서 `100 − 사용한 비율`로 변환합니다.
- **리셋까지 남은 시간**은 전송 시점 기준 0부터 2,678,400까지의 초 단위 정수입니다. 화면에서 카운트다운하고, 0초가 되면 새 값을 기다린다는 뜻의 `AWAIT SYNC`를 표시합니다.
- 개별 값이 제공되지 않으면 `-1`을 사용합니다. 한도 자체가 없으면 그 한도의 세 칸을 모두 `-1`로 보냅니다. 예를 들어 `Q1,10080,41,258600,-1,-1,-1`은 주간 한도만 표시합니다.
- 정상 프레임에는 `OK Q1`을 응답합니다. 형식이 잘못되면 `ERR FRAME`을 응답하고 직전 정상 데이터를 유지합니다. 전송 간격은 30~60초가 적당합니다. 정상 프레임이 2분간 들어오지 않으면 화면이 `DATA STALE`로 바뀌며, 다음 정상 프레임을 받으면 복구합니다.

관련 문서 · [Nano 33 BLE 핀 배치](https://docs.arduino.cc/resources/pinouts/ABX00030-full-pinout.pdf) · [Nano 33 BLE Rev2 핀 배치](https://docs.arduino.cc/resources/pinouts/ABX00071-full-pinout.pdf) · [U8g2 OLED 설정](https://github.com/olikraus/u8g2/wiki/u8g2setupcpp) · [Codex 계정 한도 조회](https://learn.chatgpt.com/docs/app-server#6-rate-limits-chatgpt)

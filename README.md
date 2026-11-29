# GPT Desk Meter

**GPT·Codex를 얼마나 더 쓸 수 있는지 책상 위 작은 화면에 띄웁니다.**

코딩하다가 한도 경고가 뜨면 남은 양이 얼마인지, 언제 다시 쓸 수 있는지 확인하러 작업 화면을 벗어나게 되죠. GPT Desk Meter는 그 숫자를 옆에 띄워 두려고 만든 기기예요.

처음에는 **1~4단계까지만** 해 보세요. Arduino IDE에서 `DEMO`를 보내면 아래 예시가 뜹니다. 그 화면이 뜨면 배선과 펌웨어부터 확인한 거예요. 내 계정의 숫자를 자동으로 띄우려면 Windows에서 값을 받아 보내는 프로그램이 필요합니다.

```text
GPT DESK METER       DEMO
─────────────────────────
5H             R 01:24:20
 72% LEFT     [███████  ]
WEEK            R 2D 23H
 41% LEFT     [████     ]
```

*연습용 숫자입니다. 위 화면에서는 5시간 한도가 72% 남았고, 1시간 24분 20초 뒤에 리셋됩니다. 주간 한도도 같은 방식으로 읽으면 돼요.*

## 1단계 · OLED에 점퍼선 4가닥 꽂기

| 준비물 | 확인할 것 |
| --- | --- |
| Arduino Nano 33 BLE | PC의 USB 포트에 연결합니다. |
| 128×64 I²C OLED | `GND`, `VCC`, `SDA`, `SCL`이 있는 **3.3V 지원** 모듈입니다. 기본 컨트롤러는 SSD1306이고 SH1106도 지원합니다. |
| USB 데이터 케이블 | Nano 포트에 맞는 케이블을 준비합니다. 충전 전용 케이블은 COM 포트가 잡히지 않습니다. |
| 점퍼선 4가닥 | Nano와 OLED 양쪽에 핀이 튀어나와 있다면 암–암 점퍼선을 씁니다. |

**USB를 뽑고** OLED에 인쇄된 핀 이름을 기준으로 아래처럼 연결하세요. 모듈마다 핀의 순서가 다를 수 있습니다.

![Nano 33 BLE와 4핀 I²C OLED 배선도. Nano의 3V3, GND, A4, A5를 OLED의 VCC, GND, SDA, SCL에 각각 연결합니다.](docs/wiring.png)

| OLED 핀 | Nano 핀 | 하는 일 |
| --- | --- | --- |
| GND | GND | 두 기기의 전압 기준을 연결합니다. |
| VCC | 3V3 | OLED에 3.3V 전원을 공급합니다. |
| SDA | A4 | 화면에 보낼 데이터를 전달합니다. |
| SCL | A5 | 데이터를 보내는 타이밍을 맞춥니다. |

Nano 33 BLE의 신호 핀은 3.3V용입니다. 모듈의 **전원과 I²C 신호가 모두 3.3V를 지원**하는지 확인하세요. [Nano 33 BLE 핀 배치](https://docs.arduino.cc/resources/pinouts/ABX00030-full-pinout.pdf) · [Nano 33 BLE Rev2 핀 배치](https://docs.arduino.cc/resources/pinouts/ABX00071-full-pinout.pdf)

KiCad에서 확인할 때는 [회로도 원본](hardware/board.kicad_sch)을 열면 됩니다. U1은 Nano, U2는 OLED이며, `PWR_FLAG`는 전기 규칙 검사에 공통 접지를 알려 주는 표시입니다. [회로도 미리보기](hardware/schematic.png) · [설계 설명](hardware/DESIGN.md)

## 2단계 · Arduino IDE 준비하기

1. [Arduino IDE 2](https://www.arduino.cc/en/software)를 설치합니다.
2. IDE 왼쪽 **보드 매니저**에서 `Arduino Mbed OS Nano Boards`를 검색해 설치합니다. 이 패키지가 있어야 IDE에서 Nano 33 BLE를 선택할 수 있어요.
3. IDE 왼쪽 **라이브러리 매니저**에서 `U8g2`를 찾아 설치합니다. OLED에 글자와 막대를 그리는 데 씁니다.

두 항목에 **설치됨**이 뜨면 다음 단계로 넘어가세요.

## 3단계 · Nano에 펌웨어 올리기

1. [GPTDeskMeter_1.0.0.ino](firmware/GPTDeskMeter_1.0.0/GPTDeskMeter_1.0.0.ino)를 엽니다. 같은 폴더의 `MeterProtocol.h`도 필요하니 파일 하나만 따로 옮기지 마세요.
2. OLED가 **SH1106**이면 스케치 위쪽의 `#define GPT_DESK_METER_SH1106 0`에서 `0`을 `1`로 바꿉니다. SSD1306이면 그대로 두세요.
3. Nano를 USB에 연결합니다. IDE 상단에서 **Arduino Nano 33 BLE**와 연결된 **COM 포트**를 고릅니다. IDE에 Rev2 항목이 따로 보이면 보드에 적힌 모델과 맞춰 고르세요. 포트 후보가 여러 개라면 USB를 뺐다 꽂았을 때 새로 나타나는 포트가 Nano입니다.
4. 왼쪽 위 **업로드(→)**를 누릅니다.

**OLED에 `AWAITING PC`가 뜨면 성공입니다.** 보드는 켜져 있고, 화면에 띄울 숫자를 기다리고 있어요. [Arduino 스케치 업로드 안내](https://support.arduino.cc/hc/en-us/articles/4733418441116-Upload-a-sketch-in-Arduino-IDE)

OLED 주소는 `0x3C`, `0x3D` 순서로 자동 확인합니다. 같은 주소를 쓰는 모듈도 있으니 SSD1306과 SH1106 중 어느 쪽인지는 모듈 사양에서 확인하세요. [U8g2 OLED 설정](https://github.com/olikraus/u8g2/wiki/u8g2setupcpp)

## 4단계 · 계정 연동 없이 화면 먼저 보기

Arduino IDE에서 **시리얼 모니터**를 엽니다. PC에서 Nano로 짧은 글자를 보내고, Nano가 보낸 답을 읽을 수 있는 창이에요. **115200 baud**와 **새 줄(Newline)**을 고른 다음 아래를 입력하고 엔터를 누르세요.

```text
DEMO
```

**`OK DEMO`가 보이고 OLED에 72%와 41%가 뜨면 성공입니다.** 숫자 옆의 시간이 줄어드는지도 확인해 보세요.

| 입력 | 응답과 화면 변화 |
| --- | --- |
| `STATUS` | `GPTDM/1 DEMO OLED=0x3C`처럼 데이터 상태와 OLED 주소가 나옵니다. 주소는 모듈에 따라 달라집니다. |
| `CLEAR` | `OK CLEAR`가 돌아오고 대기 화면으로 돌아갑니다. |

리셋 동작도 바로 시험해 볼 수 있어요. 아래 한 줄을 보내면 **5시간 한도가 72% 남은 상태**가 나오고, 5초 뒤 잔여량 자리가 `--%`로 바뀌며 `AWAIT SYNC`가 뜹니다.

```text
Q1,300,72,5,-1,-1,-1
```

## 자주 막히는 곳

| 증상 | 먼저 확인할 것 |
| --- | --- |
| COM 포트가 안 보임 | USB 데이터 케이블인지 확인합니다. 계속 안 보이면 Nano의 RESET 버튼을 빠르게 두 번 누르고 새 COM 포트가 나타나는지 살펴보세요. |
| 업로드 성공 후 화면이 검음 | 시리얼 모니터에서 `STATUS`를 보내세요. `OLED=NONE`이면 USB를 뽑고 전원과 SDA/SCL 배선을 확인합니다. 주소가 나오는데 화면이 비어 있거나 깨지면 해상도와 SSD1306/SH1106 설정을 확인합니다. |
| `DEMO`에 응답이 없음 | COM 포트, `115200 baud`, **새 줄(Newline)** 설정을 확인하세요. 명령은 대문자로 보냅니다. |
| `DATA STALE`이 뜸 | 마지막 사용량 입력이 2분을 넘겼다는 뜻입니다. PC 프로그램을 확인하거나 시리얼 모니터에서 새 값을 보내세요. |

COM 포트와 업로드 문제는 Arduino 공식 안내에서도 확인할 수 있습니다. [업로드 문제 해결](https://support.arduino.cc/hc/en-us/articles/4403365313810-If-your-sketch-doesn-t-upload)

## 컴퓨터는 숫자를 보내고, 보드는 초를 셉니다

PC는 계정의 한도를 읽어서 한 줄을 보냅니다. Nano는 그 값을 받은 시각을 기억해 **PC가 다시 보내기 전에도** 시계처럼 1초씩 줄여 보여줘요. 리셋까지 0초가 되어도 새 잔여량을 PC에서 받기 전까지는 지난 값을 지우고 `AWAIT SYNC`를 띄웁니다.

```text
PC에서 숫자 전송 → Nano에서 한 줄씩 읽고 검사 → 남은 시간 계산 → OLED 표시
      USB                 handleLine()           secondsLeft()     renderDisplay()
```

- [GPTDeskMeter_1.0.0.ino](firmware/GPTDeskMeter_1.0.0/GPTDeskMeter_1.0.0.ino)에서 `setup()`과 `loop()`부터 읽으면 흐름을 잡기 쉽습니다. `setup()`은 시작할 때 한 번 USB 시리얼과 OLED를 준비합니다. `loop()`는 그 뒤로 계속 돌면서 새 입력을 읽고 화면을 갱신합니다.
- [MeterProtocol.h](firmware/GPTDeskMeter_1.0.0/MeterProtocol.h)의 `parseSnapshot()`은 숫자 6개를 검증합니다. 중간에 잘못된 값이 들어오면 기존 화면 데이터가 유지됩니다. `secondsLeft()`는 PC가 보낸 시간에서 수신 후 흐른 시간을 뺍니다.

## PC 프로그램을 연결할 때

PC 프로그램은 한도 값을 읽어 **115200 baud**로 아래 형식의 ASCII 한 줄을 보냅니다. 줄 끝은 LF 또는 CRLF를 사용하세요. PC 프로그램을 실행하기 전에 IDE 시리얼 모니터를 닫으면 COM 포트를 사용할 수 있습니다. [Codex 한도 조회 공식 문서](https://learn.chatgpt.com/docs/app-server#6-rate-limits-chatgpt)

```text
Q1,한도1_분,한도1_잔여%,한도1_리셋_초,한도2_분,한도2_잔여%,한도2_리셋_초
Q1,300,72,5060,10080,41,258600
```

| 필드 | 값과 의미 |
| --- | --- |
| 한도 길이 | 1~44,640분. `300`은 `5H`, `10080`은 `WEEK`로 표시됩니다. |
| 잔여 비율 | 0~100의 정수. PC가 사용한 비율을 조회했다면 `100 − 사용한 비율`을 정수로 보내세요. |
| 리셋까지 남은 시간 | 전송 시점 기준 0~2,678,400초. OLED는 0초가 되면 `AWAIT SYNC`를 표시합니다. |

값이 제공되지 않으면 해당 필드에 `-1`을 넣습니다. **한도 자체가 없으면 그 한도의 세 필드를 모두 `-1`**로 보내세요. 예를 들어 `Q1,10080,41,258600,-1,-1,-1`은 주간 한도만 표시합니다.

`OK Q1`은 새 사용량을 반영했다는 응답입니다. `ERR FRAME`이면 값의 순서와 범위를 확인하세요. 다음 정상 프레임이 들어오면 화면을 갱신합니다. PC는 30~60초 간격으로 값을 보내면 2분 뒤 `DATA STALE`이 뜨기 전에 계속 갱신할 수 있습니다.

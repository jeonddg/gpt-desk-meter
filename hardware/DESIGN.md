# GPT Desk Meter 모듈 연결

Nano 33 BLE와 128×64 I²C OLED 모듈을 점퍼선 네 가닥으로 연결한다. PC의 USB 데이터 케이블이 Nano의 전원과 시리얼 통신을 담당한다. Nano의 온보드 3.3 V 출력을 OLED 전원에 사용한다.

| 네트 | U1 Arduino Nano 33 BLE | U2 OLED 모듈 |
| --- | --- | --- |
| +3V3 | 3V3 출력 | VCC |
| I2C_SDA | A4 | SDA |
| I2C_SCL | A5 | SCL |
| GND | GND | GND |

심볼은 연결에 쓰는 단자만 그리며 핀 번호 대신 모듈에 인쇄된 핀 이름을 사용한다. 두 모듈의 내부 회로는 각 제조사 자료를 따른다. Nano 33 BLE 및 Rev2의 3V3, GND, A4, A5 핀 배치를 확인했다. OLED 실물 모델과 단자 순서는 아직 확인되지 않았다. 3.3 V 전원 및 신호를 지원하는 완성 모듈을 전제로 한다.

GND의 PWR_FLAG는 공통 접지가 USB로 구동되는 Nano 쪽에서 제공됨을 ERC에 알려준다. 실제로 연결할 부품은 아니다.

- [Nano 33 BLE 핀 배치](https://docs.arduino.cc/resources/pinouts/ABX00030-full-pinout.pdf)
- [Nano 33 BLE Rev2 핀 배치](https://docs.arduino.cc/resources/pinouts/ABX00071-full-pinout.pdf)

/*
 * GPT Desk Meter 펌웨어
 *
 * PC → USB 시리얼 → Nano 33 BLE → I²C → OLED
 *
 * PC가 한도와 리셋까지 남은 초를 한 줄로 보내면, Nano는 그 줄을 검증해
 * 마지막으로 받은 값과 받은 시각을 저장한다. 이후에는 새 줄이 오기
 * 전에도 Nano가 직접 초를 세므로 화면의 카운트다운은 계속 움직인다.
 *
 * 리셋까지 0초 → 이전 주기의 잔여량을 지우고 새 값을 기다린다.
 * 새 값 없이 2분 → 화면 전체를 DATA STALE로 바꾼다.
 * 시리얼 모니터에서 DEMO → 예시 숫자로 OLED와 배선부터 확인한다.
 *
 * 처음 읽을 때는 맨 아래 setup()과 loop()에서 시작하면 된다.
 * 숫자 해석과 시간 계산은 MeterProtocol.h에 들어 있다.
 */

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <stdio.h>
#include <string.h>

#include "MeterProtocol.h"

// 기본값 0은 SSD1306입니다. 128×64 I²C 모듈의 컨트롤러가 SH1106이면 1로 바꿉니다.
// I²C 주소로는 두 종류를 구분할 수 없어서 여기서 직접 선택합니다.
#ifndef GPT_DESK_METER_SH1106
#define GPT_DESK_METER_SH1106 0
#endif

#if GPT_DESK_METER_SH1106
U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
#else
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
#endif

constexpr unsigned long kSerialBaud = 115200;
constexpr uint32_t kDisplayProbeMs = 3000;
constexpr uint32_t kMinDrawMs = 125;
constexpr uint32_t kClockDrawMs = 1000;
constexpr uint8_t kScreenWidth = 128;
constexpr uint8_t kDisplayAddresses[] = {0x3C, 0x3D};

// 스냅샷은 PC가 한 번에 보내 준 한도 묶음이다. 받은 시각과 같이 보관해야
// 같은 값에서 카운트다운을 이어가다 새 값이 들어올 때 기준을 다시 잡을 수 있다.
meter::Snapshot snapshot{};
uint32_t lastTick = 0;
uint64_t uptimeMs = 0;
uint64_t receivedAtMs = 0;
uint64_t lastDrawMs = 0;
uint64_t lastProbeMs = 0;
uint8_t displayAddress = 0;
bool hasSnapshot = false;
bool demoMode = false;
bool redraw = true;

// USB 데이터는 여러 번에 나뉘어 도착할 수 있습니다. 줄바꿈까지 여기에 모읍니다.
char line[64];
size_t lineLength = 0;
bool discardLine = false;

// OLED 오른쪽 위와 STATUS 응답에 쓰는 상태를 한 곳에서 결정한다.
// 데모는 계속 볼 수 있도록 일반 데이터에만 2분 제한을 적용한다.
const char* statusLabel() {
  if (!hasSnapshot) {
    return "WAIT";
  }
  if (demoMode) {
    return "DEMO";
  }
  return uptimeMs - receivedAtMs >= meter::kStaleAfterMs ? "STALE" : "LIVE";
}

// 새 숫자로 바꿀 때 받은 시각도 함께 갱신한다. 이 시각이 카운트다운의 출발점이다.
void setSnapshot(const meter::Snapshot& next, bool demo) {
  snapshot = next;
  receivedAtMs = uptimeMs;
  hasSnapshot = true;
  demoMode = demo;
  redraw = true;
}

// 줄 하나가 완성됐을 때 호출된다. Q1은 PC에서 쓰고 나머지 명령은 손으로 보낼 수 있다.
// STATUS는 OLED가 검은 상태에서도 주소와 데이터 상태를 확인할 수 있게 한다.
void handleLine(const char* message) {
  if (strncmp(message, "Q1,", 3) == 0) {
    // Q1은 사용량 프레임의 버전입니다. 접두어 뒤의 숫자 6개를 모두 검증한 후 반영합니다.
    meter::Snapshot next{};
    if (meter::parseSnapshot(message + 3, next)) {
      setSnapshot(next, false);
      Serial.println("OK Q1");
    } else {
      Serial.println("ERR FRAME");
    }
  } else if (strcmp(message, "DEMO") == 0) {
    // 실제 입력과 같은 그리기 경로를 사용합니다. 화면에는 DEMO가 표시됩니다.
    const meter::Snapshot demo = {{{300, 72, 5060}, {10080, 41, 258600}}};
    setSnapshot(demo, true);
    Serial.println("OK DEMO");
  } else if (strcmp(message, "CLEAR") == 0) {
    hasSnapshot = false;
    demoMode = false;
    redraw = true;
    Serial.println("OK CLEAR");
  } else if (strcmp(message, "STATUS") == 0) {
    Serial.print("GPTDM/1 ");
    Serial.print(statusLabel());
    Serial.print(" OLED=");
    if (displayAddress != 0) {
      Serial.print("0x");
      Serial.println(displayAddress, HEX);
    } else {
      Serial.println("NONE");
    }
  } else {
    Serial.println("ERR COMMAND");
  }
}

// USB에서 지금 도착해 있는 바이트만 읽는다. 줄이 반만 왔다면 모아 둔 채로
// loop()로 돌아가고, 다음 반복에서 이어 읽는다.
void pollSerial() {
  // 한 번에 최대 128바이트만 읽어, 입력 중에도 카운트다운과 화면을 갱신할 수 있게 합니다.
  for (uint16_t budget = 0; budget < 128 && Serial.available() > 0; ++budget) {
    const int byte = Serial.read();
    if (byte < 0) {
      return;
    }
    if (byte == '\n') {
      if (discardLine) {
        Serial.println("ERR LINE");
      } else {
        // LF와 CRLF를 모두 허용합니다. 버퍼에 문자열 끝 표시를 넣고 명령을 해석합니다.
        if (lineLength > 0 && line[lineLength - 1] == '\r') {
          --lineLength;
        }
        if (lineLength > 0) {
          line[lineLength] = '\0';
          handleLine(line);
        }
      }
      lineLength = 0;
      discardLine = false;
    } else if (!discardLine) {
      // 너무 길거나 깨진 줄은 다음 줄바꿈까지 버립니다.
      // 잘린 뒷부분이 새 명령으로 해석되는 것을 막기 위해서입니다.
      if ((byte != '\r' && (byte < 32 || byte > 126)) ||
          lineLength == sizeof(line) - 1) {
        discardLine = true;
      } else {
        line[lineLength++] = static_cast<char>(byte);
      }
    }
  }
}

bool i2cResponds(uint8_t address) {
  Wire.beginTransmission(address);
  // Mbed Nano는 빈 전송을 읽기 요청으로 처리합니다. 이 OLED는 쓰기로 확인합니다.
  // 0x00은 뒤에 명령이 온다는 표시, 0xE3은 화면을 바꾸지 않는 NOP입니다.
  Wire.write(static_cast<uint8_t>(0x00));
  Wire.write(static_cast<uint8_t>(0xE3));
  return Wire.endTransmission() == 0;
}

// 주소가 이미 확인된 OLED라면 연결만 확인한다. 처음 찾았거나 기존 주소가
// 응답하지 않을 때만 후보 주소를 다시 보고, 응답한 OLED를 초기화한다.
void probeDisplay() {
  lastProbeMs = uptimeMs;
  if (displayAddress != 0 && i2cResponds(displayAddress)) {
    return;
  }

  displayAddress = 0;
  for (const uint8_t address : kDisplayAddresses) {
    if (i2cResponds(address)) {
      displayAddress = address;
      // Wire는 7비트 주소를 받고 U8g2는 같은 값을 1비트 왼쪽으로 이동한 형태를 받습니다.
      oled.setI2CAddress(address << 1);
      oled.begin();
      oled.setContrast(96);
      redraw = true;
      return;
    }
  }
}

void drawRight(uint8_t right, uint8_t baseline, const char* text) {
  const uint8_t width = oled.getStrWidth(text);
  oled.drawStr(right >= width ? right - width : 0, baseline, text);
}

void drawHeader(const char* status) {
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(0, 9, "GPT DESK METER");
  drawRight(kScreenWidth, 9, status);
  oled.drawHLine(0, 12, kScreenWidth);
}

void formatWindow(char* text, size_t size, long minutes) {
  if (minutes == 10080) {
    snprintf(text, size, "WEEK");
  } else if (minutes % 1440 == 0) {
    snprintf(text, size, "%ldD", minutes / 1440);
  } else if (minutes % 60 == 0) {
    snprintf(text, size, "%ldH", minutes / 60);
  } else {
    snprintf(text, size, "%ldM", minutes);
  }
}

// 하루 미만은 시:분:초로 보여준다. 하루 이상이면 작은 화면에 맞게 일과 시간만 표시한다.
// 0초가 되면 보드가 계정 한도를 추정할 수 없으므로 PC가 보내는 새 값을 기다린다.
void formatReset(char* text, size_t size, long seconds) {
  if (seconds == meter::kUnknown) {
    snprintf(text, size, "RESET --");
  } else if (seconds == 0) {
    snprintf(text, size, "AWAIT SYNC");
  } else if (seconds >= 86400) {
    snprintf(text, size, "R %ldD %02ldH", seconds / 86400, seconds / 3600 % 24);
  } else {
    snprintf(text, size, "R %02ld:%02ld:%02ld", seconds / 3600,
             seconds / 60 % 60, seconds % 60);
  }
}

// 한도 한 줄을 그린다. top을 바꾸면 같은 코드로 두 번째 한도도 아래에 그릴 수 있다.
void drawWindow(const meter::Window& window, uint8_t top, uint64_t elapsedMs) {
  char text[16];
  const long remainingSeconds = meter::secondsLeft(window, elapsedMs);
  // 리셋 시각이 지났다면 이전 주기의 잔여량을 숨기고 새 값이 올 때까지 기다립니다.
  const bool showPercent = remainingSeconds != 0 && window.remainingPercent != meter::kUnknown;

  formatWindow(text, sizeof(text), window.minutes);
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(0, top + 8, text);
  oled.drawStr(34, top + 22, "LEFT");
  formatReset(text, sizeof(text), remainingSeconds);
  drawRight(kScreenWidth, top + 8, text);

  oled.setFont(u8g2_font_8x13B_tf);
  if (showPercent) {
    snprintf(text, sizeof(text), "%3ld%%", static_cast<long>(window.remainingPercent));
  } else {
    snprintf(text, sizeof(text), " --%%");
  }
  oled.drawStr(0, top + 22, text);

  constexpr uint8_t kBarX = 63;
  constexpr uint8_t kBarWidth = kScreenWidth - kBarX;
  oled.drawFrame(kBarX, top + 14, kBarWidth, 8);
  if (showPercent && window.remainingPercent > 0) {
    // 픽셀 수를 올림해 1%처럼 작은 양도 막대에 보이게 합니다.
    const uint8_t fill = ((kBarWidth - 4) * window.remainingPercent + 99) / 100;
    oled.drawBox(kBarX + 2, top + 16, fill, 4);
  }
}

void drawMessage(const char* title, const char* detail) {
  oled.setFont(u8g2_font_9x15_tf);
  oled.drawStr((kScreenWidth - oled.getStrWidth(title)) / 2, 35, title);
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr((kScreenWidth - oled.getStrWidth(detail)) / 2, 51, detail);
}

void renderDisplay() {
  // 버퍼는 화면 한 장을 담는 메모리입니다. 글자와 막대를 다 그린 뒤 한 번에 보냅니다.
  oled.clearBuffer();
  drawHeader(statusLabel());

  const uint64_t elapsedMs = uptimeMs - receivedAtMs;
  if (!hasSnapshot) {
    drawMessage("AWAITING PC", "USB SERIAL 115200");
  } else if (!demoMode && elapsedMs >= meter::kStaleAfterMs) {
    // 오래된 잔여량이 현재 사용량으로 보이지 않도록 안내 화면으로 바꾼다.
    drawMessage("DATA STALE", "CHECK PC SYNC");
  } else {
    uint8_t top = 15;
    for (const meter::Window& window : snapshot.windows) {
      if (window.minutes != meter::kUnknown) {
        drawWindow(window, top, elapsedMs);
        top += 25;
      }
    }
    if (top == 15) {
      drawMessage("NO QUOTA DATA", "CHECK ACCOUNT");
    }
  }
  oled.sendBuffer();
  lastDrawMs = uptimeMs;
  redraw = false;
}

void setup() {
  // 부팅 때 USB 시리얼과 I²C를 준비합니다. PC 프로그램이 연결될 때까지 기다릴 필요는 없습니다.
  Serial.begin(kSerialBaud);
  Wire.begin();
  lastTick = millis();
  probeDisplay();
}

void loop() {
  const uint32_t tick = millis();
  // millis()는 약 49.7일 뒤 0으로 돌아갑니다. 두 값을 부호 없는 정수로 빼면
  // 이 경계를 지나도 직전 반복부터 흐른 시간이 나오므로 64비트 시계에 더할 수 있습니다.
  uptimeMs += tick - lastTick;
  lastTick = tick;
  pollSerial();

  if (uptimeMs - lastProbeMs >= kDisplayProbeMs) {
    probeDisplay();
  }
  // 새 데이터는 짧은 간격으로 반영하고, 두 데이터 사이에는 초 단위로 화면을 갱신합니다.
  const uint64_t sinceDraw = uptimeMs - lastDrawMs;
  if (displayAddress != 0 &&
      ((redraw && sinceDraw >= kMinDrawMs) || (hasSnapshot && sinceDraw >= kClockDrawMs))) {
    renderDisplay();
  }
  delay(1);
}

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <stdio.h>
#include <string.h>

#include "MeterProtocol.h"

// Change to 1 for a 128x64 I2C OLED with an SH1106 controller.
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

char line[64];
size_t lineLength = 0;
bool discardLine = false;

const char* statusLabel() {
  if (!hasSnapshot) {
    return "WAIT";
  }
  if (demoMode) {
    return "DEMO";
  }
  return uptimeMs - receivedAtMs >= meter::kStaleAfterMs ? "STALE" : "LIVE";
}

void setSnapshot(const meter::Snapshot& next, bool demo) {
  snapshot = next;
  receivedAtMs = uptimeMs;
  hasSnapshot = true;
  demoMode = demo;
  redraw = true;
}

void handleLine(const char* message) {
  if (strncmp(message, "Q1,", 3) == 0) {
    meter::Snapshot next{};
    if (meter::parseSnapshot(message + 3, next)) {
      setSnapshot(next, false);
      Serial.println("OK Q1");
    } else {
      Serial.println("ERR FRAME");
    }
  } else if (strcmp(message, "DEMO") == 0) {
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

void pollSerial() {
  // Limit work per loop so incoming traffic cannot starve the screen.
  for (uint16_t budget = 0; budget < 128 && Serial.available() > 0; ++budget) {
    const int byte = Serial.read();
    if (byte < 0) {
      return;
    }
    if (byte == '\n') {
      if (discardLine) {
        Serial.println("ERR LINE");
      } else {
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
  // An empty transmission on Mbed Nano probes with a read. These OLEDs
  // accept a write of the command control byte followed by NOP instead.
  Wire.write(static_cast<uint8_t>(0x00));
  Wire.write(static_cast<uint8_t>(0xE3));
  return Wire.endTransmission() == 0;
}

void probeDisplay() {
  lastProbeMs = uptimeMs;
  if (displayAddress != 0 && i2cResponds(displayAddress)) {
    return;
  }

  displayAddress = 0;
  for (const uint8_t address : kDisplayAddresses) {
    if (i2cResponds(address)) {
      displayAddress = address;
      // Wire uses 7-bit addresses. U8g2 expects the shifted address.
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

void drawWindow(const meter::Window& window, uint8_t top, uint64_t elapsedMs) {
  char text[16];
  const long remainingSeconds = meter::secondsLeft(window, elapsedMs);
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
  oled.clearBuffer();
  drawHeader(statusLabel());

  const uint64_t elapsedMs = uptimeMs - receivedAtMs;
  if (!hasSnapshot) {
    drawMessage("AWAITING PC", "USB SERIAL 115200");
  } else if (!demoMode && elapsedMs >= meter::kStaleAfterMs) {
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
  Serial.begin(kSerialBaud);
  Wire.begin();
  lastTick = millis();
  probeDisplay();
}

void loop() {
  const uint32_t tick = millis();
  // Each delta uses unsigned subtraction, so millis() rollover preserves time.
  uptimeMs += tick - lastTick;
  lastTick = tick;
  pollSerial();

  if (uptimeMs - lastProbeMs >= kDisplayProbeMs) {
    probeDisplay();
  }
  const uint64_t sinceDraw = uptimeMs - lastDrawMs;
  if (displayAddress != 0 &&
      ((redraw && sinceDraw >= kMinDrawMs) || (hasSnapshot && sinceDraw >= kClockDrawMs))) {
    renderDisplay();
  }
  delay(1);
}

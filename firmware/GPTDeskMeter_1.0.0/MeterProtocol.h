#pragma once

#include <stdint.h>

namespace meter {

constexpr int32_t kUnknown = -1;
constexpr int32_t kMaxWindowMinutes = 31 * 24 * 60;
constexpr int32_t kMaxResetSeconds = kMaxWindowMinutes * 60;
constexpr uint32_t kStaleAfterMs = 120000;

struct Window {
  int32_t minutes;
  int32_t remainingPercent;
  int32_t resetSeconds;
};

struct Snapshot {
  Window windows[2];
};

inline bool readField(const char*& cursor, int32_t maxValue, bool last,
                      int32_t& result) {
  if (cursor[0] == '-' && cursor[1] == '1') {
    result = kUnknown;
    cursor += 2;
  } else {
    if (*cursor < '0' || *cursor > '9') {
      return false;
    }

    int32_t value = 0;
    do {
      const int32_t digit = *cursor++ - '0';
      if (value > maxValue / 10 || (value == maxValue / 10 && digit > maxValue % 10)) {
        return false;
      }
      value = value * 10 + digit;
    } while (*cursor >= '0' && *cursor <= '9');
    result = value;
  }

  if (last) {
    return *cursor == '\0';
  }
  if (*cursor != ',') {
    return false;
  }
  ++cursor;
  return true;
}

// The caller supplies the text after Q1,. Publish only after all fields validate.
inline bool parseSnapshot(const char* cursor, Snapshot& result) {
  Snapshot parsed{};
  for (uint8_t index = 0; index < 2; ++index) {
    Window& window = parsed.windows[index];
    if (!readField(cursor, kMaxWindowMinutes, false, window.minutes) ||
        !readField(cursor, 100, false, window.remainingPercent) ||
        !readField(cursor, kMaxResetSeconds, index == 1, window.resetSeconds)) {
      return false;
    }
    if (window.minutes == 0 || (window.minutes == kUnknown &&
        (window.remainingPercent != kUnknown || window.resetSeconds != kUnknown))) {
      return false;
    }
  }
  result = parsed;
  return true;
}

inline int32_t secondsLeft(const Window& window, uint64_t elapsedMs) {
  if (window.resetSeconds == kUnknown) {
    return kUnknown;
  }
  const uint64_t elapsedSeconds = elapsedMs / 1000;
  if (elapsedSeconds >= static_cast<uint32_t>(window.resetSeconds)) {
    return 0;
  }
  return window.resetSeconds - static_cast<int32_t>(elapsedSeconds);
}

}  // namespace meter

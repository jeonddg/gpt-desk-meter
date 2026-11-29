/*
 * USB로 받은 사용량 한 줄을 검사하고 카운트다운을 계산한다.
 *
 * 예시: Q1,300,72,5060,-1,-1,-1
 * 앞의 세 값 → 5시간 한도, 72% 남음, 받은 뒤 5,060초 후 리셋.
 * 뒤의 세 값 → 두 번째 한도 없음.
 *
 * 숫자 여섯 개를 임시 저장 공간에 먼저 읽는다. 하나라도 잘못되면
 * 전체 줄을 거절하기 때문에 화면에 보이던 마지막 정상 값이 남는다.
 */

#pragma once

#include <stdint.h>

namespace meter {

// -1은 PC가 값을 제공하지 않았다는 뜻입니다. 0%와 리셋까지 0초는 유효한 값입니다.
constexpr int32_t kUnknown = -1;
constexpr int32_t kMaxWindowMinutes = 31 * 24 * 60;
constexpr int32_t kMaxResetSeconds = kMaxWindowMinutes * 60;
constexpr uint32_t kStaleAfterMs = 120000;

// 한도를 화면에 그릴 때 필요한 값 세 개. resetSeconds의 기준은 이 값을 받은 시각이다.
struct Window {
  int32_t minutes;
  int32_t remainingPercent;
  int32_t resetSeconds;
};

struct Snapshot {
  // 계정마다 한도 구성이 달라서 두 칸 가운데 한 칸 또는 둘 다 비어 있을 수 있습니다.
  Window windows[2];
};

// cursor는 다음에 읽을 문자의 위치다. 숫자 하나를 읽고 쉼표를 넘어 다음 칸으로 간다.
// 마지막 칸이면 쉼표 대신 문자열 끝을 확인해 뒤에 값이 더 붙은 줄을 거절한다.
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
      // 새 자릿수를 더하기 전에 검사하면, 너무 긴 숫자도 오버플로 없이 거절할 수 있습니다.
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

// 호출자는 Q1,을 떼고 넘긴다. 한도마다 기간, 잔여 비율, 리셋까지 남은 초 순서로 읽는다.
inline bool parseSnapshot(const char* cursor, Snapshot& result) {
  Snapshot parsed{};
  for (uint8_t index = 0; index < 2; ++index) {
    Window& window = parsed.windows[index];
    if (!readField(cursor, kMaxWindowMinutes, false, window.minutes) ||
        !readField(cursor, 100, false, window.remainingPercent) ||
        !readField(cursor, kMaxResetSeconds, index == 1, window.resetSeconds)) {
      return false;
    }
    // 기간이 -1이면 한도 자체가 없다. 잔여량이나 리셋 초만 채워진 줄은 뜻이 모호해 거절한다.
    if (window.minutes == 0 || (window.minutes == kUnknown &&
        (window.remainingPercent != kUnknown || window.resetSeconds != kUnknown))) {
      return false;
    }
  }
  result = parsed;
  return true;
}

// 남은 초 = PC가 보낸 초 − 보드가 받은 뒤 흐른 초.
// 시간이 없으면 -1, 시간이 다 됐으면 0을 돌려줘 화면에서 두 경우를 구분한다.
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

}

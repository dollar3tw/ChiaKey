#pragma once

// 英文模式游標標記的純邏輯：要不要顯示、放在哪裡、多久再問一次游標位置。
// 不碰 AppKit，所以能用 Scripts/test-mode-indicator-placement.sh 單獨測試。
// 座標沿用 AppKit 螢幕座標：原點在左下，y 往上增加。
namespace OVCModeIndicatorPlacement {

struct Point {
  double x;
  double y;
};

struct Rect {
  double x;
  double y;
  double width;
  double height;
};

// 標記與游標之間的間距。
const double HorizontalGap = 4.0;
const double VerticalGap = 2.0;
// 拿不到游標位置時，標記離螢幕下緣的距離。
const double FallbackBottomMargin = 24.0;

// 平常多久重問一次游標位置（滑鼠點到別處時，輸入法不會收到通知）。
const double NormalInterval = 0.4;
// 問一次游標位置超過這個秒數，就視為前景 App 回應很慢。
const double SlowQueryThreshold = 0.05;
// 前景 App 回應慢時改用的間隔，避免輸入法跟著它一起頓。
const double SlowInterval = 3.0;

inline bool shouldShow(bool preferenceEnabled, bool englishMode,
                       bool hasActiveClient) {
  return preferenceEnabled && englishMode && hasActiveClient;
}

// 游標寬度是零，所以只有行高能判斷前景 App 有沒有回報游標位置。
inline bool caretIsKnown(const Rect &caret) { return caret.height > 0.0; }

// 預設放在游標右下方：不蓋住正在打的字，也不擋住游標本身。
// 下方放不下就改放上方，右邊放不下就改放左邊。
inline Point originBesideCaret(const Rect &caret, const Rect &visible,
                               double size) {
  Point origin;
  origin.x = caret.x + caret.width + HorizontalGap;
  origin.y = caret.y - size - VerticalGap;
  if (origin.y < visible.y) {
    origin.y = caret.y + caret.height + VerticalGap;
  }
  if (origin.x + size > visible.x + visible.width) {
    origin.x = caret.x - size - HorizontalGap;
  }
  return origin;
}

// 前景 App 不回報游標位置時，退到螢幕下緣中央。
inline Point fallbackOrigin(const Rect &visible, double size) {
  Point origin;
  origin.x = visible.x + (visible.width - size) / 2.0;
  origin.y = visible.y + FallbackBottomMargin;
  return origin;
}

inline double nextQueryInterval(double lastQuerySeconds) {
  return lastQuerySeconds > SlowQueryThreshold ? SlowInterval : NormalInterval;
}

}  // namespace OVCModeIndicatorPlacement

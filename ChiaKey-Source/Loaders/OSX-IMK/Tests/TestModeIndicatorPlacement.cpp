#include "../OVCModeIndicatorPlacement.h"
#include <cassert>
#include <cstdio>

using namespace OVCModeIndicatorPlacement;

int main() {
  // 三個條件缺一不可：偏好設定開啟、英文模式中、有作用中的輸入框。
  assert(shouldShow(true, true, true));
  assert(!shouldShow(false, true, true));
  assert(!shouldShow(true, false, true));
  assert(!shouldShow(true, true, false));

  // 游標是零寬度，只有行高能代表「有回報位置」。
  Rect unknown = {0, 0, 0, 0};
  Rect caret = {500, 400, 0, 18};
  assert(!caretIsKnown(unknown));
  assert(caretIsKnown(caret));

  const double size = 20;
  Rect screen = {0, 0, 1440, 900};

  // 一般情況：游標右下方。
  Point p = originBesideCaret(caret, screen, size);
  assert(p.x == 504);
  assert(p.y == 378);

  // 游標貼近螢幕下緣：改放游標上方，不能掉出畫面。
  Rect bottomCaret = {500, 10, 0, 18};
  p = originBesideCaret(bottomCaret, screen, size);
  assert(p.x == 504);
  assert(p.y == 30);

  // 游標貼近螢幕右緣：改放游標左邊。
  Rect rightCaret = {1430, 400, 0, 18};
  p = originBesideCaret(rightCaret, screen, size);
  assert(p.x == 1406);
  assert(p.y == 378);

  // 第二個螢幕的原點不是 (0, 0)，邊界要以該螢幕為準。
  Rect secondScreen = {1440, -200, 1920, 1080};
  Rect secondCaret = {1500, -195, 0, 18};
  p = originBesideCaret(secondCaret, secondScreen, size);
  assert(p.x == 1504);
  assert(p.y == -175);

  // 拿不到游標位置：螢幕下緣中央。
  p = fallbackOrigin(screen, size);
  assert(p.x == 710);
  assert(p.y == 24);
  p = fallbackOrigin(secondScreen, size);
  assert(p.x == 2390);
  assert(p.y == -176);

  // 前景 App 回應快就照常問，回應慢就拉長間隔。
  assert(nextQueryInterval(0.001) == NormalInterval);
  assert(nextQueryInterval(SlowQueryThreshold) == NormalInterval);
  assert(nextQueryInterval(0.2) == SlowInterval);

  std::puts("mode indicator placement: ok");
  return 0;
}

// The page's picture switch: whether the camera's picture is wanted, and in which size.
// It was written into the sketch itself until 1 December 2026, where no test on a computer
// reaches; a misplaced "else" there then meant that asking for the picture left it off, and
// only the board showed it (the phone said "Video off"). So the decisions live here, in plain
// C++, and tests/test_core.py tries each of them.
#pragma once
#include <stdint.h>

namespace hf {

struct PicSwitch {
  bool want = false;          // a phone asked for pictures
  int size = 1;               // ... 1 = 480 x 480, 2 = 640 x 480, 3 = "fast": the small 240 x 240, a picture with every result
  bool none = false;          // the camera board turned out to send no pictures
  uint32_t asked_ms = 0;      // when a phone last asked for or fetched one
  static const uint32_t IDLE_MS = 6000;   // nobody fetching for this long: no pictures

  // The page's switch. sz 0 = off, 1, 2 or 3 = on in that size. Returns 0, or why it stays as it was.
  const char *set(int sz, bool may, uint32_t now) {
    if (sz != 0 && !may) return "the picture is for the ground only";
    if (sz != 0) {
      size = (sz == 2 || sz == 3) ? sz : 1;
      none = false;
      asked_ms = now;
    }
    want = sz != 0;
    return 0;
  }
  // a phone fetched a picture (or asked for one that was not there yet)
  void fetched(uint32_t now) { asked_ms = now; }
  // once every turn of the loop: off where it may not be had, and off when nobody has fetched for a while
  void tick(bool may, uint32_t now) {
    if (want && (!may || (int32_t)(now - asked_ms) > (int32_t)IDLE_MS)) want = false;
  }
  // the camera board answered three requests without a picture
  void board_sends_none() { none = true; want = false; }
};

}  // namespace hf

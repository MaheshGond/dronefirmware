#include "lights.h"

namespace hf {

// Inside the maker's limits with room on the side that matters: a 0's high time decides
// whether the LED reads a 0, and 300 ns is the middle of its 220 to 380 ns.
const BitTime LED_BIT0 = {300, 1000};        // 1300 ns in all
const BitTime LED_BIT1 = {700, 700};         // 1400 ns in all
const uint32_t LED_FRAME_GAP_US = 300;

static Rgb shade(uint8_t r, uint8_t g, uint8_t b, uint8_t level) {
  Rgb c;
  c.r = (uint8_t)((r * (uint32_t)level + 127) / 255);
  c.g = (uint8_t)((g * (uint32_t)level + 127) / 255);
  c.b = (uint8_t)((b * (uint32_t)level + 127) / 255);
  return c;
}

Rgb light(State st, uint32_t now_ms, int led, uint8_t level) {
  const Rgb dark = {0, 0, 0};
  const bool left = (led % 2) == 0;
  const bool slow = (now_ms / 500) % 2 == 0;       // on for half of every second
  const bool fast = (now_ms / 125) % 2 == 0;       // four times a second
  const Rgb side = left ? shade(255, 0, 0, level) : shade(0, 255, 0, level);
  switch (st) {
    case State::NO_LINK:
      return slow ? shade(255, 0, 0, level) : dark;
    case State::STANDBY:
      return shade(0, 0, 255, level);
    case State::STARTING:
      return fast ? shade(255, 110, 0, level) : dark;
    case State::FLYING:
      return side;
    case State::LANDING:
      return slow ? side : dark;
    case State::PILOT:
      return shade(170, 170, 170, level);          // three colours at once: no brighter than one
  }
  return dark;
}

uint16_t led_ticks(uint16_t ns, float tick_ns) {
  if (tick_ns <= 0) return 0;
  return (uint16_t)(ns / tick_ns + 0.5f);
}

int led_bits(const Rgb *px, int n, uint8_t *out, int max) {
  if (n < 0 || 24 * n > max) return 0;
  int k = 0;
  for (int i = 0; i < n; i++) {
    const uint8_t grb[3] = {px[i].g, px[i].r, px[i].b};
    for (int c = 0; c < 3; c++)
      for (int bit = 7; bit >= 0; bit--) out[k++] = (uint8_t)((grb[c] >> bit) & 1);
  }
  return k;
}

}  // namespace hf

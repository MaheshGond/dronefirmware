// lights: what the LEDs on the companion deck's nose show, and the pulses that tell them.
//
// The deck from R6 on carries two addressable LEDs (Worldsemi WS2812B-2020-V6): the first in
// the chain is left of the printed word FRONT, the second right of it.  A strip of the same
// kind chained on the deck's DO pad comes after them.
//
// Plain C++ with no Arduino in it, like pilot.cpp: the same file is tested on a computer
// (tests/).  The sketch file only turns the pulses listed here into an output.
#pragma once
#include <stdint.h>
#include "pilot.h"

namespace hf {

struct Rgb {
  uint8_t r, g, b;
};

// What LED number `led` shows at time now_ms for the pilot's state, at brightness `level`
// (0 to 255).  LED 0 is the left one, LED 1 the right one; further ones repeat the pair.
//
//   NO_LINK    red, blinking slowly        nothing heard from the flight controller
//   STANDBY    blue, steady                on the ground, disarmed, the link is up
//   STARTING   amber, blinking fast        arming and taking off: keep clear
//   FLYING     left red, right green       an aircraft's position lights: which way it points
//   LANDING    the same, blinking slowly   coming down
//   PILOT      white, steady               somebody with a transmitter flies it
Rgb light(State st, uint32_t now_ms, int led, uint8_t level);

// One bit as the LED's maker asks for it.  The sheet of the WS2812B-2020-V6 gives:
//   a 0:  high for 220 to 380 ns, then low for 580 to 1000 ns
//   a 1:  high for 580 to 1000 ns, then low for 580 to 1000 ns
//   a bit lasts 1250 ns or more; 280 us or more of low ends a frame
struct BitTime {
  uint16_t high_ns, low_ns;
};
extern const BitTime LED_BIT0, LED_BIT1;
extern const uint32_t LED_FRAME_GAP_US;      // low for at least this long between two frames

// A time in nanoseconds as a whole number of an output's clock ticks, to the nearest tick.
uint16_t led_ticks(uint16_t ns, float tick_ns);

// The colours of n LEDs as the bits they are sent as: for each LED green, red, blue, each
// with its highest bit first.  Writes 24 values of 0 or 1 per LED to out and returns how
// many, or 0 if they do not fit max.
int led_bits(const Rgb *px, int n, uint8_t *out, int max);

}  // namespace hf

#include "setup.h"
#include "golden.h"
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace hf {

static_assert(GOLDEN_N <= SU_MAXP, "the golden file holds more settings than the set-up page can (SU_MAXP)");

namespace {

const float R2D = 57.29578f;
const uint32_t LINK_MS = 2500;
const uint32_t PARAM_WAIT_MS = 700;   // a setting's read or write answered within this, or asked again
const int PARAM_TRIES = 3;            // ... this many times; no answer then: not on the board (yet)
const int PARAM_WINDOW = 4;           // settings asked for at once
const uint32_t PAGE_GONE_MS = 60000;  // the page silent this long: the step is stopped
const uint8_t D_SETTINGS = 1, D_MOTORS = 2;

// the state of one golden setting on the board
enum : uint8_t { I_UNKNOWN, I_SAME, I_DIFF, I_MISSING, I_WROTE, I_WFAIL };

const char *const STEP_KEY[SU_COUNT] = {"connect", "settings", "tilt", "accel", "level", "sensors", "battery", "motors", "finish"};

// ArduCopter's quad X (FRAME_CLASS 1, FRAME_TYPE 1). Corners in the order of ArduPilot's motor
// test, seen from above, front = camera end: 0 front right (A), 1 rear right (B), 2 rear left (C),
// 3 front left (D).
const uint8_t CORNER_MOTOR[4] = {1, 4, 2, 3};      // the motor at each corner (its output's function: 32 + this)
const uint8_t CORNER_CW[4] = {0, 1, 0, 1};         // ... and whether it must turn clockwise
// A quad built "props out" carries FRAME_TYPE 3 (ArduCopter's "H": the same places and motor numbers as
// X, every motor turning the other way). The owner sets that on the bench (12 December 2026, one quad).
// The page then leaves the frame type alone and checks the motors for that layout: each corner must
// turn the opposite way to CORNER_CW. Frame type and directions must agree, or yaw works backwards.
const float FRAME_TYPE_OUT = 3.0f;
// A quad set up with NO flow and range sensor (the owner's choice of 12 December 2026, "fly without it"):
// these four settings, all four together, set on the bench. Such a quad has no position estimate and is
// flown without position hold (pilot.h). The page leaves the set alone, and passes the sensor step with
// those words. One or two of the four alone is a muddle, and is put back to the tested values.
const char *const BARE_NAMES[4] = {"FLOW_TYPE", "RNGFND1_TYPE", "EK3_SRC1_VELXY", "EK3_SRC1_POSZ"};
const float BARE_SET[4] = {0, 0, 0, 1};
const uint8_t MOTOR_TEST[4] = {1, 3, 4, 2};        // the motor test number that turns motor 1..4
const char *const CORNER[4] = {"front right", "rear right", "rear left", "front left"};
const char *const SERVO_FN[4] = {"SERVO1_FUNCTION", "SERVO2_FUNCTION", "SERVO3_FUNCTION", "SERVO4_FUNCTION"};
const uint16_t TURNING_RPM = 300;                   // the ESC's speed above which a motor counts as turning (the kit's figure)
// The pre-arm checks' battery, standing (no load), volts a cell: from this a first hover is no worry;
// between the two a short one only; below the second, charge it or swap it.
const float CELL_OK = 3.80f, CELL_MIN = 3.60f;

// the battery script on the card (golden/scripts/msci_batt_detect.lua): its levels for 2S and 3S
const char *const BATT_NAMES[4] = {"BATT_LOW_VOLT", "BATT_CRT_VOLT", "MOT_BAT_VOLT_MAX", "MOT_BAT_VOLT_MIN"};
const float BATT_SET[2][4] = {{6.8f, 6.5f, 8.4f, 6.6f}, {10.2f, 9.75f, 12.6f, 9.9f}};
const float V_NONE = 4.5f, V_MIN2 = 5.6f, V_SPLIT = 8.8f, V_MAX3 = 13.2f;

// the accelerometer calibration's positions 1..6 as the board asks for them: the axis that must
// carry gravity (0 x forward, 1 y right, 2 z down) and the sign of its reading there
const int8_t ACAL_AXIS[7] = {-1, 2, 1, 1, 0, 0, 2};
const int8_t ACAL_SIGN[7] = {0, -1, 1, -1, -1, 1, 1};
const char *const ACAL_NAME[7] = {"", "level, on its feet", "on its left side", "on its right side",
                                  "nose down", "nose up", "on its back"};
const char *const ACC_NAMES[6] = {"INS_ACCOFFS_X", "INS_ACCOFFS_Y", "INS_ACCOFFS_Z",
                                  "INS_ACCSCAL_X", "INS_ACCSCAL_Y", "INS_ACCSCAL_Z"};
const char *const ACC2_NAMES[6] = {"INS_ACC2OFFS_X", "INS_ACC2OFFS_Y", "INS_ACC2OFFS_Z",
                                   "INS_ACC2SCAL_X", "INS_ACC2SCAL_Y", "INS_ACC2SCAL_Z"};
// Steps 4, 5 and 7 are hands-on only (owner, 9 December 2026, after the page's own calibrations left
// quad 1 drifting: "you give feel of calibrating from tool not actually doing it, run what actually
// worked in our testing on 3rd dec"): the person lays the quad on its six sides, stands it and turns
// it, and compares a meter, each checked against the board's readings, and nothing is written. The
// flight controller keeps its own calibration. Step 4 refuses a board whose own calibration looks never
// done or out of bounds: a scale outside these, or every offset 0 with every scale 1, on either IMU.
const float ACC_SCALE_MIN = 0.95f, ACC_SCALE_MAX = 1.05f;

const char *pose_name(int axis, int sign) {
  for (int p = 1; p <= 6; p++)
    if (ACAL_AXIS[p] == axis && ACAL_SIGN[p] == sign) return ACAL_NAME[p];
  return "tilted";
}

// The kit's rule: whole numbers exactly (180222 is not 180223), fractions within a hundred-
// thousandth (the board sends every value as a 32-bit float: 0.8 comes back as 0.79999995).
bool same_value(float a, float b) {
  if (a == roundf(a) && b == roundf(b)) return a == b;
  float d = fabsf(a - b), m = fabsf(a) > fabsf(b) ? fabsf(a) : fabsf(b);
  return d <= 1e-5f || d <= 1e-5f * m;
}

uint8_t classify(int i, float v) {
  const GoldenParam &g = GOLDEN[i];
  if (same_value(v, g.value)) return I_SAME;
  // a quad built props out: its frame type counts as right and is never written back to X
  if (!strcmp(g.name, "FRAME_TYPE") && same_value(v, FRAME_TYPE_OUT)) return I_SAME;
  // a hover thrust this board has learned in flight: any value but ArduCopter's own starting 0.35
  if ((g.flags & GF_LEARNED) && v >= 0.10f && v <= 0.80f && fabsf(v - 0.35f) > 0.001f) return I_SAME;
  return I_DIFF;
}

int golden_index(const char *name) {
  for (int i = 0; i < GOLDEN_N; i++)
    if (!strcmp(GOLDEN[i].name, name)) return i;
  return -1;
}

// "k1=v1&k2=v2": the value of key, false if it is not there
bool arg(const char *q, const char *key, char *val, size_t max) {
  size_t kl = strlen(key);
  for (const char *s = q; s && *s;) {
    const char *e = strchr(s, '&');
    size_t len = e ? (size_t)(e - s) : strlen(s);
    if (len > kl && !strncmp(s, key, kl) && s[kl] == '=') {
      size_t vl = len - kl - 1;
      if (vl >= max) vl = max - 1;
      memcpy(val, s + kl + 1, vl);
      val[vl] = 0;
      return true;
    }
    s = e ? e + 1 : 0;
  }
  return false;
}

bool num(const char *q, const char *key, double *v) {
  char buf[32];
  if (!arg(q, key, buf, sizeof(buf))) return false;
  char *end = 0;
  double f = strtod(buf, &end);
  if (end == buf || *end || !isfinite(f)) return false;
  *v = f;
  return true;
}

// a reply or a view, written piece by piece; a piece that does not fit spoils the whole
struct Out {
  char *o;
  int max, n = 0;
  bool bad = false;
  Out(char *out, int m) : o(out), max(m) {
    if (max > 0) o[0] = 0;
    else bad = true;
  }
  void f(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
    if (bad) return;
    va_list ap;
    va_start(ap, fmt);
    int k = vsnprintf(o + n, (size_t)(max - n), fmt, ap);
    va_end(ap);
    if (k < 0 || n + k >= max) {
      bad = true;
      return;
    }
    n += k;
  }
  void s(const char *t) {                 // a JSON string
    if (bad) return;
    if (n + 3 >= max) { bad = true; return; }
    o[n++] = '"';
    for (; t && *t; t++) {
      char c = *t;
      if (n + 4 >= max) { bad = true; return; }
      if (c == '"' || c == '\\') { o[n++] = '\\'; o[n++] = c; }
      else o[n++] = (c < 32 || c > 126) ? ' ' : c;
    }
    o[n++] = '"';
    o[n] = 0;
  }
  int done() const { return bad ? 0 : n; }
};

float wrap180(float d) {                   // (no loop: a huge or broken number must not spin)
  if (!isfinite(d)) return 0.0f;
  d = fmodf(d + 180.0f, 360.0f);
  if (d < 0) d += 360.0f;
  return d - 180.0f;
}

float median4(const uint16_t v[4]) {
  uint16_t s[4] = {v[0], v[1], v[2], v[3]};
  for (int i = 0; i < 4; i++)
    for (int j = i + 1; j < 4; j++)
      if (s[j] < s[i]) { uint16_t t = s[i]; s[i] = s[j]; s[j] = t; }
  return 0.5f * (s[1] + s[2]);
}

bool has_word(const char *t, const char *w) {   // w (lower case) in t, any case
  size_t n = strlen(w);
  for (; t && *t; t++) {
    size_t i = 0;
    while (i < n && t[i] && (char)tolower((unsigned char)t[i]) == w[i]) i++;
    if (i == n) return true;
  }
  return false;
}

}  // namespace

// ---------------------------------------------------------------- pieces tested on their own
uint8_t motors_verdict(const uint16_t rpm[4], const uint16_t peak[4], const uint16_t other[4], char *d, int dn, bool *back) {
  *back = false;
  bool telem = false;
  for (int k = 0; k < 4; k++)
    if (peak[k] > TURNING_RPM || other[k] > TURNING_RPM) telem = true;
  if (!telem) {
    snprintf(d, (size_t)dn, "the ESC reports no motor speed: the flight controller would refuse to take off");
    return R_FAIL;
  }
  for (int k = 0; k < 4; k++)
    if (other[k] > TURNING_RPM) {
      snprintf(d, (size_t)dn, "asked for the %s motor, another output turned: the motors are found again in step 8", CORNER[k]);
      *back = true;
      return R_FAIL;
    }
  for (int k = 0; k < 4; k++)
    if (peak[k] <= TURNING_RPM) {
      snprintf(d, (size_t)dn, "the %s motor did not start: check its three solder joints and that it turns freely", CORNER[k]);
      return R_FAIL;
    }
  float med = median4(rpm);
  if (med <= TURNING_RPM) {
    snprintf(d, (size_t)dn, "the motors started, but the ESC reports no steady speed for them");
    return R_FAIL;
  }
  uint16_t lo = 65535, hi = 0;
  for (int k = 0; k < 4; k++) {
    if (rpm[k] < lo) lo = rpm[k];
    if (rpm[k] > hi) hi = rpm[k];
  }
  for (int k = 0; k < 4; k++)
    if (rpm[k] < 0.6f * med) {
      snprintf(d, (size_t)dn, "the %s motor turns slowly (%u rpm, the others about %.0f): does it spin freely?", CORNER[k], rpm[k], med);
      return R_FAIL;
    }
  for (int k = 0; k < 4; k++)
    if (rpm[k] < 0.8f * med) {
      snprintf(d, (size_t)dn, "every motor turns, %u-%u rpm at idle; the %s one a little slow", lo, hi, CORNER[k]);
      return R_WARN;
    }
  snprintf(d, (size_t)dn, "every motor turns, %u-%u rpm at idle", lo, hi);
  return R_PASS;
}

uint8_t step_for_complaint(const char *t) {
  // (a missing calibration sends nowhere: step 4 is hands-on only and calibrates nothing, so an
  // instructor sees to it; the page says so in plain words)
  if (has_word(t, "rc not") || has_word(t, "frame")) return SU_SETTINGS;   // the tested settings are not all there
  if (has_word(t, "msci")) return SU_BATTERY;                             // the battery script does not accept the pack
  return SU_NONE;
}

bool motor_plan(const uint8_t corner[4], const uint8_t cw[4], uint32_t rv_now, bool props_out, uint8_t fn_new[4],
                uint32_t *rv_new, const char **why) {
  uint8_t used = 0;
  for (int o = 0; o < 4; o++) {
    if (corner[o] > 3) { *why = "an output has no corner yet"; return false; }
    if (used & (1u << corner[o])) { *why = "two outputs turned the motor at the same corner"; return false; }
    used = (uint8_t)(used | (1u << corner[o]));
  }
  uint32_t rv = rv_now;
  for (int o = 0; o < 4; o++) {
    fn_new[o] = (uint8_t)(32 + CORNER_MOTOR[corner[o]]);
    bool must_cw = (CORNER_CW[corner[o]] != 0) != props_out;
    if ((cw[o] != 0) != must_cw) rv ^= (1u << o);   // the wrong way round: the ESC turns it back
  }
  *rv_new = rv;
  *why = 0;
  return true;
}

int motor_test_number(uint8_t fn) { return (fn >= 33 && fn <= 36) ? MOTOR_TEST[fn - 33] : 0; }

bool golden_accepts(const char *name, float v) {
  int i = golden_index(name);
  return i >= 0 && classify(i, v) == I_SAME;
}

// Which corner the person has tipped down, from the change of the flight controller's own attitude
// (degrees, roll right side down positive, pitch nose up positive): 0 front right, 1 rear right,
// 2 rear left, 3 front left; -1 while it is not plainly tipped toward one corner.
int corner_of_tilt(float d_roll, float d_pitch) {
  if (fabsf(d_roll) < 7.0f || fabsf(d_pitch) < 7.0f || fabsf(d_roll) + fabsf(d_pitch) < 18.0f) return -1;
  bool nose_down = d_pitch < 0, right_down = d_roll > 0;
  return nose_down ? (right_down ? 0 : 3) : (right_down ? 1 : 2);
}

void pose_of(float ax, float ay, float az, int *axis, int *sign, float *share) {
  float v[3] = {ax, ay, az};
  int k = 0;
  for (int i = 1; i < 3; i++)
    if (fabsf(v[i]) > fabsf(v[k])) k = i;
  float len = sqrtf(ax * ax + ay * ay + az * az);
  *axis = k;
  *sign = v[k] > 0 ? 1 : -1;
  *share = len > 0 ? fabsf(v[k]) / len : 0.0f;
}

void board_tilt(float ax, float ay, float az, float *pitch_up, float *right_down) {
  *pitch_up = atan2f(ax, sqrtf(ay * ay + az * az));
  *right_down = atan2f(-ay, -az);
}

void FlowFit::add(float bx, float by, float fx, float fy) {
  if (!isfinite(bx) || !isfinite(by) || !isfinite(fx) || !isfinite(fy)) return;
  if (fabsf(bx) >= 0.5f) roll_n++;
  if (fabsf(by) >= 0.5f) pitch_n++;
  float b2 = bx * bx + by * by;
  if (b2 < 0.04f) return;                  // turning slower than 0.2 rad/s: too still to tell anything
  bb += b2;
  ff += (double)fx * fx + (double)fy * fy;
  dot += (double)bx * fx + (double)by * fy;
  cross += (double)bx * fy - (double)by * fx;
  n++;
}
float FlowFit::angle_deg() const { return (float)(atan2(cross, dot) * 57.29578); }
float FlowFit::agree() const {
  return (bb > 0 && ff > 0) ? (float)(sqrt(dot * dot + cross * cross) / sqrt(bb * ff)) : 0.0f;
}
float FlowFit::scale() const { return bb > 0 ? (float)sqrt(ff / bb) : 0.0f; }

// ---------------------------------------------------------------- the engine
Setup::Setup() : want_firmware(GOLDEN_FIRMWARE), want_board(GOLDEN_BOARD) {
  memset(texts, 0, sizeof(texts));
  memset(job, 0, sizeof(job));
  memset(streams, 0, sizeof(streams));
  memset(imu, 0, sizeof(imu));
  memset(att, 0, sizeof(att));
  memset(res, 0, sizeof(res));
  memset(ist, 0, sizeof(ist));
  memset(igot, 0, sizeof(igot));
  for (int i = 0; i < SU_MAXP; i++) itype[i] = mav::PARAM_TYPE_REAL32;
  memset(s_why, 0, sizeof(s_why));
  memset(pre, 0, sizeof(pre));
  bak[0] = 0;
}

bool Setup::link(uint32_t now) const {
  return pilot && pilot->fc.seen && now - pilot->fc.last_heartbeat_ms <= LINK_MS;
}

bool Setup::gate_ok() const {
  if (!ident) return false;
  size_t n = strlen(want_firmware);
  if (strncmp(fw, want_firmware, n) || (fw[n] && fw[n] != ' ')) return false;
  return !want_board || !strcmp(board, want_board);
}

const char *Setup::gate_why() const {
  static char why[150];
  snprintf(why, sizeof(why), "it runs %s on %s, and this quad needs %s on %s: ask an instructor", fw[0] ? fw : "unknown firmware",
           board[0] ? board : "an unknown board", want_firmware, want_board ? want_board : "any board");
  return why;
}

uint32_t Setup::epoch(uint32_t now) const {
  if (!epoch_off) return 0;
  return (uint32_t)((epoch_off + (int64_t)now) / 1000);
}

void Setup::say(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);
  msg_warn = false;
}

void Setup::warn(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);
  msg_warn = true;
}

void Setup::set_dirty(uint8_t bits, bool on) {
  uint8_t d = on ? (uint8_t)(dirty | bits) : (uint8_t)(dirty & ~bits);
  if (d != dirty) {
    dirty = d;
    save_wanted = true;
  }
}

void Setup::reset_results() {
  memset(res, 0, sizeof(res));
  dirty = 0;
  bak_n = 0;
  bak[0] = 0;
  save_wanted = true;
}

// ---------------------------------------------------------------- what the flight controller says
void Setup::on_fc_msg(const mav::Msg &m, uint32_t now) {
  switch (m.id) {
    case mav::ID_PARAM_VALUE: {
      char name[17];
      mav::param_name(m, name);
      for (int i = 0; i < jnext; i++) {
        JItem &it = job[i];
        if (strcmp(it.name, name)) continue;
        if (it.st == J_SENT) jfly--;
        it.st = J_GOT;                     // (a late answer after giving up counts as well)
        it.got = m.f32(0);
        it.type = m.u8(24);
        break;
      }
      break;
    }
    case mav::ID_COMMAND_ACK:
      if (c_active && m.u16(0) == c_cmd) {
        c_res = m.u8(2);
        c_active = false;
      }
      break;
    case mav::ID_COMMAND_LONG:          // the board asking for a position in its accelerometer calibration
      if (m.u16(28) == mav::CMD_ACCELCAL_VEHICLE_POS) {
        acal_pos = (uint32_t)m.f32(0);
        acal_ms = now;
      }
      break;
    case mav::ID_STATUSTEXT:
      on_text(m, now);
      break;
    case mav::ID_RAW_IMU: {
      Imu &s = imu[imu_i];
      imu_i = (imu_i + 1) % IMUS;
      s.ax = m.i16(8);                     // milli-g, the board's own axes after its orientation setting
      s.ay = m.i16(10);
      s.az = m.i16(12);
      float gx = fabsf((float)m.i16(14)), gy = fabsf((float)m.i16(16)), gz = fabsf((float)m.i16(18));
      s.g = (gx > gy ? (gx > gz ? gx : gz) : (gy > gz ? gy : gz)) * 0.05729578f;   // mrad/s to deg/s
      // the level step's half turn, from the gyro itself: with no compass the flight controller's
      // heading need not follow a quad turned by hand while it is disarmed
      if (cur == SU_LEVEL && (ph == 3 || ph == 4) && imu_ms && now - imu_ms < 200)
        l_turn += (float)m.i16(18) * 0.001f * (float)(now - imu_ms) * 0.001f * R2D;
      s.ms = now;
      imu_ms = now;
      break;
    }
    case mav::ID_ATTITUDE: {
      uint32_t t = m.u32(0);
      if (fc_boot && t + 3000 < fc_boot) {  // it restarted: ask again what it is
        ident = false;
        ident_tries = 0;
        ident_ms = now;
      }
      fc_boot = t ? t : 1;
      Att &a = att[att_i];
      att_i = (att_i + 1) % ATTS;
      a.r = m.f32(4) * R2D;
      a.p = m.f32(8) * R2D;
      a.y = m.f32(12) * R2D;
      a.ms = now;
      break;
    }
    case mav::ID_OPTICAL_FLOW: {           // ArduPilot sends the flow rate and the flow less the body rate
      float fx = m.f32(26), fy = m.f32(30);
      flow_f[0] = fx;
      flow_f[1] = fy;
      flow_b[0] = fx - m.f32(8);
      flow_b[1] = fy - m.f32(12);
      flow_q = m.u8(25);
      flow_ms = now;
      break;
    }
    case mav::ID_DISTANCE_SENSOR:
      if (m.u8(12) == 25) {
        rng_cm = m.u16(8);
        rng_min = m.u16(4);
        rng_max = m.u16(6);
        rng_ms = now;
      }
      break;
    case mav::ID_ESC_TELEMETRY_1_TO_4:
      for (int i = 0; i < 4; i++) esc_rpm[i] = m.u16(24 + 2 * i);
      esc_ms = now;
      if (sp_on) {                         // the spin in progress: the fastest each output went, and its steady speed
        uint32_t t = now - sp_ms;
        for (int i = 0; i < 4; i++) {
          if (esc_rpm[i] > sp_peak[i]) sp_peak[i] = esc_rpm[i];
          if (t >= sp_len / 2 && t + 100 <= sp_len) {
            sp_sum[i] += esc_rpm[i];
            sp_cnt[i]++;
          }
        }
      }
      break;
    default:
      break;
  }
}

void Setup::on_text(const mav::Msg &m, uint32_t now) {
  Text &t = texts[text_n % TEXTS];
  int n = 0;
  for (; n < 50 && m.payload[1 + n]; n++) {
    char c = (char)m.payload[1 + n];
    t.t[n] = (c < 32 || c > 126) ? ' ' : c;
  }
  t.t[n] = 0;
  t.sev = m.u8(0);
  t.ms = now;
  text_n++;
  // the banner: "ArduCopter V4.7.3 (c37bb8a9)", "MicoAir743v2 00400024 35335116 34343432", "Frame: QUAD/X"
  const char *s = t.t;
  if (!strncmp(s, "Ardu", 4)) {
    const char *v = strstr(s, " V");
    if (v && v[2] >= '0' && v[2] <= '9') {
      int k = 0;
      while (s[k] && s[k] != '(' && k < (int)sizeof(fw) - 1) k++;
      while (k > 0 && s[k - 1] == ' ') k--;
      memcpy(fw, s, (size_t)k);
      fw[k] = 0;
      board[0] = uid[0] = 0;
      ident = true;
      ident_done = false;
      ident_at = now;
    }
  } else if (!strncmp(s, "Frame: ", 7)) {
    strncpy(frame, s + 7, sizeof(frame) - 1);
    frame[sizeof(frame) - 1] = 0;
  } else {
    // a board's name and its unique number in three words of eight hex digits
    char name[24];
    unsigned w[3];
    char tail;
    if (sscanf(s, "%23s %8X %8X %8X%c", name, &w[0], &w[1], &w[2], &tail) == 4 && strlen(s) == strlen(name) + 27) {
      bool hex = true;
      for (int i = (int)strlen(name) + 1; s[i]; i++)
        if (!(s[i] == ' ' || (s[i] >= '0' && s[i] <= '9') || (s[i] >= 'A' && s[i] <= 'F'))) hex = false;
      if (hex) {
        strncpy(board, name, sizeof(board) - 1);
        board[sizeof(board) - 1] = 0;
        snprintf(uid, sizeof(uid), "%08X%08X%08X", w[0], w[1], w[2]);
      }
    }
  }
}

void Setup::ident_tick(uint32_t now) {
  bool l = link(now);
  if (l && !was_link) {                    // just heard: ask what it is in a moment
    ident = false;
    ident_tries = 0;
    ident_ms = now;
  }
  was_link = l;
  if (!l) return;
  if (ident) {
    if (!ident_done && now - ident_at >= 1200) {   // the rest of the banner has come by now
      ident_done = true;
      if (uid[0] && strcmp(uid, rec_uid)) {
        if (rec_uid[0]) reset_results();   // another flight controller: what was recorded is not about this one
        strncpy(rec_uid, uid, sizeof(rec_uid) - 1);
        rec_uid[sizeof(rec_uid) - 1] = 0;
        save_wanted = true;
      }
    }
    return;
  }
  if (ident_tries >= 4) return;            // it does not answer: the page says so
  if (now - ident_ms >= (ident_tries == 0 ? 800u : 2500u)) {
    mav::Msg mm;
    mav::make_command_long(&mm, pilot->fc.sysid, pilot->fc.compid, mav::CMD_DO_SEND_BANNER);
    send(mm);
    ident_ms = now;
    ident_tries++;
  }
}

int Setup::texts_since(uint32_t seq, const char *prefix, char out[][51], int max_n) const {
  int got = 0;
  uint32_t first = text_n > (uint32_t)TEXTS ? text_n - TEXTS : 0;
  if (seq < first) seq = first;
  size_t pl = strlen(prefix);
  for (uint32_t i = seq; i < text_n && got < max_n; i++) {
    const char *t = texts[i % TEXTS].t;
    if (strncmp(t, prefix, pl)) continue;
    bool seen = false;
    for (int k = 0; k < got; k++)
      if (!strcmp(out[k], t)) seen = true;
    if (seen) continue;
    strncpy(out[got], t, 50);
    out[got][50] = 0;
    got++;
  }
  return got;
}

bool Setup::imu_window(uint32_t now, uint32_t ms, float mean[3], float *spread_g, float *gyro_dps, int *n) const {
  float s[3] = {0, 0, 0}, lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, g = 0;
  int k = 0;
  for (int i = 0; i < IMUS; i++) {
    const Imu &x = imu[i];
    if (!x.ms || now - x.ms > ms) continue;
    float v[3] = {x.ax, x.ay, x.az};
    for (int j = 0; j < 3; j++) {
      s[j] += v[j];
      if (v[j] < lo[j]) lo[j] = v[j];
      if (v[j] > hi[j]) hi[j] = v[j];
    }
    if (x.g > g) g = x.g;
    k++;
  }
  *n = k;
  if (!k) return false;
  float sp = 0;
  for (int j = 0; j < 3; j++) {
    mean[j] = s[j] / k;
    if (hi[j] - lo[j] > sp) sp = hi[j] - lo[j];
  }
  *spread_g = sp / 1000.0f;
  *gyro_dps = g;
  return true;
}

bool Setup::att_window(uint32_t now, uint32_t ms, float *roll, float *pitch, float *sd, int *n) const {
  float sr = 0, sp = 0, qr = 0, qp = 0;
  int k = 0;
  for (int i = 0; i < ATTS; i++) {
    const Att &a = att[i];
    if (!a.ms || now - a.ms > ms) continue;
    sr += a.r;
    sp += a.p;
    qr += a.r * a.r;
    qp += a.p * a.p;
    k++;
  }
  *n = k;
  if (!k) return false;
  *roll = sr / k;
  *pitch = sp / k;
  float vr = qr / k - (*roll) * (*roll), vp = qp / k - (*pitch) * (*pitch);
  float v = vr > vp ? vr : vp;
  *sd = v > 0 ? sqrtf(v) : 0.0f;
  return true;
}

// ---------------------------------------------------------------- talking
void Setup::cmd(uint16_t c, float p1, float p2, float p3, float p4, float p5, float p6, float p7, int tries,
                uint32_t wait_ms) {
  c_cmd = c;
  c_p[0] = p1; c_p[1] = p2; c_p[2] = p3; c_p[3] = p4; c_p[4] = p5; c_p[5] = p6; c_p[6] = p7;
  c_res = -1;
  c_left = tries;
  c_wait = wait_ms;
  c_sent = 0;
  c_active = true;
}

void Setup::cmd_tick(uint32_t now) {
  if (!c_active) return;
  if (c_sent && now - c_sent < c_wait) return;
  if (c_left <= 0) {
    c_active = false;
    c_res = -2;
    return;
  }
  mav::Msg m;
  mav::make_command_long(&m, pilot->fc.sysid, pilot->fc.compid, c_cmd, c_p[0], c_p[1], c_p[2], c_p[3], c_p[4], c_p[5], c_p[6]);
  send(m);
  c_sent = now ? now : 1;
  c_left--;
}

void Setup::stream(uint32_t id, int32_t us, uint32_t now) {
  mav::Msg m;
  mav::make_command_long(&m, pilot->fc.sysid, pilot->fc.compid, mav::CMD_SET_MESSAGE_INTERVAL, (float)id, (float)us);
  send(m);
  int k = -1;
  for (int i = 0; i < n_streams; i++)
    if (streams[i].id == id) k = i;
  if (us > 0) {
    if (k < 0 && n_streams < 6) k = n_streams++;
    if (k >= 0) {
      streams[k].id = id;
      streams[k].us = us;
      streams[k].asked = now;
    }
  } else if (k >= 0) {
    streams[k] = streams[--n_streams];
  }
}

void Setup::streams_tick(uint32_t now) {
  for (int i = 0; i < n_streams; i++) {
    Stream &s = streams[i];
    uint32_t seen = s.id == mav::ID_RAW_IMU ? imu_ms
                  : s.id == mav::ID_ESC_TELEMETRY_1_TO_4 ? esc_ms
                  : s.id == mav::ID_OPTICAL_FLOW ? flow_ms
                  : s.id == mav::ID_DISTANCE_SENSOR ? rng_ms : now;
    if ((!seen || now - seen > 2500) && now - s.asked > 2500 && link(now)) {
      mav::Msg m;
      mav::make_command_long(&m, pilot->fc.sysid, pilot->fc.compid, mav::CMD_SET_MESSAGE_INTERVAL, (float)s.id, (float)s.us);
      send(m);
      s.asked = now;
    }
  }
}

// every rate this engine raised goes back to what the pilot asks for (pilot.cpp, request_streams),
// or to the board's own default for the ones the pilot does not use
static int32_t usual_rate(uint32_t id) {
  if (id == mav::ID_OPTICAL_FLOW || id == mav::ID_DISTANCE_SENSOR) return 200000;
  return 0;
}

// Every rate this engine raised goes back, and the engine forgets them all at once. (Until 9 December
// 2026, 02:05, this was a loop over stream(id, usual rate) until the list was empty: stream() keeps a
// rate above zero in the list, so for the flow and height sensor, whose usual rate is not zero, the
// list never emptied. The sensor step's end or stop then spun for ever holding the pilot's lock, and
// quad 1's XIAO froze at 01:52:44 when step 6 was stopped.)
void Setup::restore_streams(uint32_t now) {
  int n = n_streams;
  n_streams = 0;
  for (int i = 0; i < n; i++) {
    mav::Msg m;
    mav::make_command_long(&m, pilot->fc.sysid, pilot->fc.compid, mav::CMD_SET_MESSAGE_INTERVAL, (float)streams[i].id,
                           (float)usual_rate(streams[i].id));
    send(m);
  }
  (void)now;
}

void Setup::job_clear(bool write) {
  jn = jnext = jfly = 0;
  jwrite = write;
  jactive = false;
}

int Setup::job_add(const char *name, float want, uint8_t type) {
  if (jn >= SU_MAXP) return -1;
  JItem &it = job[jn];
  it.name = name;
  it.want = want;
  it.got = 0;
  it.type = type;
  it.st = J_IDLE;
  it.tries = 0;
  it.sent = 0;
  return jn++;
}

void Setup::job_send(int i, uint32_t now) {
  JItem &it = job[i];
  mav::Msg m;
  if (jwrite) mav::make_param_set(&m, pilot->fc.sysid, pilot->fc.compid, it.name, it.want, it.type);
  else mav::make_param_request_read(&m, pilot->fc.sysid, pilot->fc.compid, it.name);
  send(m);
  it.sent = now ? now : 1;
  it.tries++;
}

void Setup::job_tick(uint32_t now) {
  if (!jactive) return;
  for (int i = 0; i < jnext; i++) {
    JItem &it = job[i];
    if (it.st != J_SENT || now - it.sent < PARAM_WAIT_MS) continue;
    if (it.tries >= PARAM_TRIES) {
      it.st = J_NONE;
      jfly--;
      continue;
    }
    job_send(i, now);
  }
  while (jfly < PARAM_WINDOW && jnext < jn) {
    job[jnext].st = J_SENT;
    jfly++;
    job_send(jnext, now);
    jnext++;
  }
  if (job_done()) jactive = false;
}

int Setup::job_find(const char *name) const {
  for (int i = 0; i < jn; i++)
    if (!strcmp(job[i].name, name)) return i;
  return -1;
}

bool Setup::job_got(const char *name, float *v) const {
  int i = job_find(name);
  if (i < 0 || job[i].st != J_GOT) return false;
  *v = job[i].got;
  return true;
}

void Setup::reboot_start(uint32_t now) {
  cmd(mav::CMD_PREFLIGHT_REBOOT_SHUTDOWN, 1, 0, 0, 0, 0, 0, 0, 2, 1500);
  rb_ph = 1;
  rb_ms = now;
  rb_boot = fc_boot;
}

// 0 while it restarts, 1 when it is back and settled, -1 when it refused or did not come back
int Setup::reboot_tick(uint32_t now) {
  const Telemetry &f = pilot->fc;
  switch (rb_ph) {
    case 1:                                // asked: waiting for it to go quiet, or for its clock to start again
      if (now - f.last_heartbeat_ms > 1200 || (rb_boot && fc_boot && fc_boot + 2000 < rb_boot)) {
        rb_ph = 2;
        rb_ms = now;
        return 0;
      }
      if (!c_active && c_res >= 0 && c_res != mav::RESULT_ACCEPTED) return -1;
      if (now - rb_ms > 8000) return -1;
      return 0;
    case 2:                                // gone: waiting for its heartbeat again
      if (link(now) && f.last_heartbeat_ms >= rb_ms) {
        rb_ph = 3;
        rb_ms = now;
        return 0;
      }
      if (now - rb_ms > 40000) return -1;
      return 0;
    case 3:                                // back: time for its sensors, its position filter and its script
      if (now - rb_ms >= 3000) {
        rb_ph = 0;
        return 1;
      }
      return 0;
    default:
      return -1;
  }
}

// ---------------------------------------------------------------- the steps, in general
// The set-up goes in order. The step to do next is the first that has not passed; while the flight
// controller runs other software than the tested one, it is step 1 again.
int Setup::next_step() const {
  if (ident && ident_done && !gate_ok()) return SU_CONNECT;
  for (int i = 0; i < SU_COUNT; i++)
    if (res[i].r != R_PASS && res[i].r != R_WARN) return i;
  return SU_COUNT;
}

// No step counts as passed while one before it has not (a record from before the order was kept may
// hold such results: they are done again, in order). A failure stays, to show what went wrong.
bool Setup::keep_in_order() {
  bool gap = false, dropped = false;
  for (int i = 0; i < SU_COUNT; i++) {
    bool passed = res[i].r == R_PASS || res[i].r == R_WARN;
    if (gap && passed) {
      memset(&res[i], 0, sizeof(res[i]));
      dropped = true;
    }
    if (!passed) gap = true;
  }
  if (dropped) save_wanted = true;
  return dropped;
}

void Setup::invalidate_from(uint8_t s) {
  for (int i = s; i < SU_COUNT; i++)
    if (res[i].r == R_PASS || res[i].r == R_WARN) memset(&res[i], 0, sizeof(res[i]));
  save_wanted = true;
}

const char *Setup::cannot_start(uint8_t s, uint32_t now) const {
  static char why[100];
  if (s >= SU_COUNT) return "no such step";
  if (!link(now)) return "no flight controller heard";
  if (pilot->fc.armed) return "the flight controller says its motors are on: wait until it is disarmed";
  State st = pilot->state();
  if (st != State::STANDBY && st != State::NO_LINK) return "the quad is not standing by on the ground";
  int nx = next_step();
  if (nx >= SU_COUNT) {
    if (s == SU_FINISH) return 0;          // all nine passed: the pre-arm checks may be run again before a flight
    return "the set-up is complete: only the pre-arm checks can be run again";
  }
  if (s != nx) {
    snprintf(why, sizeof(why), "the steps go in order, one after another: step %d is next", nx + 1);
    return why;
  }
  return 0;
}

void Setup::begin(uint8_t s, uint32_t now) {
  cur = s;
  last = s;
  ph = 0;
  ph_ms = step_ms = now;
  text_mark = text_n;
  msg[0] = err[0] = 0;
  msg_warn = false;
  c_active = false;
  rb_ph = 0;
  job_clear(false);
  switch (s) {
    case SU_CONNECT:
      ident = false;                       // a fresh look at what it is
      ident_tries = 0;
      ident_ms = now;
      break;
    case SU_SETTINGS:
      set_card = -1;
      set_apply = false;
      set_wrote = false;
      set_done = 0;
      audit_start(now);
      break;
    case SU_TILT:
      t_tries = 0;
      t_dr = t_dp = 0;
      t_nose[0] = t_nose[1] = t_right[0] = t_right[1] = 0;
      break;
    case SU_ACCEL:                         // (hands-on only: the board's own calibration is read, never changed)
      a_asked = a_taken = a_pos = 0;
      a_inside = false;
      a_have2 = false;
      a_seen = 0;
      for (int i = 0; i < 6; i++) job_add(ACC_NAMES[i], 0);
      for (int i = 0; i < 6; i++) job_add(ACC2_NAMES[i], 0);
      job_go(now);
      stream(mav::ID_RAW_IMU, 40000, now);
      break;
    case SU_LEVEL:                         // (hands-on only: measured, no trim written)
      l_accepted = false;
      job_add("AHRS_TRIM_X", 0);
      job_add("AHRS_TRIM_Y", 0);
      job_go(now);
      stream(mav::ID_RAW_IMU, 40000, now);
      break;
    case SU_SENSORS:
      s_sub = 0;
      for (int i = 0; i < 3; i++) { s_ok[i] = 0; s_why[i][0] = 0; }
      stream(mav::ID_DISTANCE_SENSOR, 100000, now);
      stream(mav::ID_OPTICAL_FLOW, 50000, now);
      break;
    case SU_BATTERY:
      b_meter = 0;
      b_new_mult = 0;
      b_pack_ms = 0;
      n_pre = 0;
      break;
    case SU_MOTORS:
      m_props = 0;
      m_no_telem = false;
      for (int i = 0; i < 4; i++) { m_have[i] = false; m_chk_rpm[i] = 0; m_started[i] = 0; m_tried[i] = 0; }
      for (int i = 0; i < 4; i++) job_add(SERVO_FN[i], 0);
      job_add("SERVO_BLH_RVMASK", 0);
      job_add("MOT_SPIN_ARM", 0);
      job_add("SERVO_BLH_BDMASK", 0);
      job_add("FRAME_TYPE", 0);
      job_go(now);
      stream(mav::ID_ESC_TELEMETRY_1_TO_4, 100000, now);
      break;
    case SU_FINISH:
      n_pre = 0;
      m_props = 0;                         // the propellers are confirmed off again, for this step's own spins
      f_read = false;
      f_back = SU_NONE;
      for (int i = 0; i < 4; i++) job_add(SERVO_FN[i], 0);   // which output is set for which corner
      job_add("MOT_SPIN_ARM", 0);
      job_go(now);
      stream(mav::ID_ESC_TELEMETRY_1_TO_4, 100000, now);
      f_k = 0;
      f_level_ms = 0;
      f_guided = false;
      f_mode_ms = 0;
      f_volt = 0;
      f_cells = 0;
      for (int i = 0; i < 4; i++) {
        f_rpm[i] = f_peak[i] = f_other[i] = 0;
        f_spun[i] = 0;
        f_it[i] = R_NONE;
        f_itd[i][0] = 0;
      }
      break;
    default:
      break;
  }
}

void Setup::finish(uint8_t r, const char *detail, uint32_t now) {
  if (cur == SU_NONE) return;
  Res &x = res[cur];
  x.r = r;
  x.when = epoch(now);
  strncpy(x.detail, detail, sizeof(x.detail) - 1);
  x.detail[sizeof(x.detail) - 1] = 0;
  if (cur == SU_MOTORS || cur == SU_FINISH) stop_motors();
  restore_streams(now);
  job_clear(false);
  c_active = false;
  cur = SU_NONE;
  msg[0] = 0;                              // the outcome speaks for itself now
  save_wanted = true;
}

void Setup::cancel(uint32_t now, const char *why) {
  if (cur == SU_NONE) return;
  if (cur == SU_MOTORS || cur == SU_FINISH) stop_motors();
  restore_streams(now);
  job_clear(false);
  c_active = false;
  rb_ph = 0;
  snprintf(msg, sizeof(msg), "Stopped: %s.", why);
  msg_warn = true;
  cur = SU_NONE;
}

void Setup::step(uint32_t now) {
  if (!pilot) return;
  if (now == 0) now = 1;
  ident_tick(now);
  cmd_tick(now);
  job_tick(now);
  streams_tick(now);
  spin_tick(now);
  if (sw_ph) sensor_tick(now);
  if (cur == SU_NONE) return;
  if (page_ms && now - page_ms > PAGE_GONE_MS) {
    cancel(now, "the set-up page was closed");
    if (cur == SU_NONE) return;
  }
  switch (cur) {
    case SU_CONNECT: tick_connect(now); break;
    case SU_SETTINGS: tick_settings(now); break;
    case SU_TILT: tick_tilt(now); break;
    case SU_ACCEL: tick_accel(now); break;
    case SU_LEVEL: tick_level(now); break;
    case SU_SENSORS: tick_sensors(now); break;
    case SU_BATTERY: tick_battery(now); break;
    case SU_MOTORS: tick_motors(now); break;
    case SU_FINISH: tick_finish(now); break;
    default: break;
  }
}

bool Setup::hold_pilot() const { return (cur != SU_NONE && cur != SU_CONNECT) || sw_ph != 0; }

const char *Setup::takeoff_block() const {
  if (cur != SU_NONE || sw_ph) return "the set-up page is busy with the flight controller";
  bool ours = !uid[0] || !rec_uid[0] || !strcmp(uid, rec_uid);
  if (ours && (dirty & D_MOTORS)) return "set-up not finished: the motor order or directions are not proven yet";
  if (ours && (dirty & D_SETTINGS)) return "set-up not finished: settings written and not checked after a restart";
  // A flight controller with no flow sensor set up is also what a fresh one looks like, with none of the
  // tested settings (its failsafes, its frame, its limits). A quad with the sensor cannot fly like that: it
  // has no height reading. One without it could, so flying without position hold is only for a quad whose
  // settings this page has checked: step 2 passed, on this flight controller.
  if (pilot && pilot->fc.sensors_known && !pilot->fc.flow_cfg && !pilot->fc.range_cfg &&
      res[SU_SETTINGS].r != R_PASS && res[SU_SETTINGS].r != R_WARN)
    return "no flow sensor set up: run set-up steps 1 and 2 first";
  return 0;
}

// ---------------------------------------------------------------- the sensor switch (not a step)
const char *Setup::sensor_switch(bool fitted, uint32_t now) {
  if (cur != SU_NONE) return "a step is under way: finish it or stop it first";
  if (sw_ph) return "the flight controller is being told already: wait a moment";
  if (!link(now)) return "no flight controller heard";
  if (pilot->fc.armed) return "the flight controller says its motors are on: wait until it is disarmed";
  State st = pilot->state();
  if (st != State::STANDBY && st != State::NO_LINK) return "the quad is not standing by on the ground";
  sw_fitted = fitted;
  sw_res = R_NONE;
  sw_msg[0] = 0;
  c_active = false;
  rb_ph = 0;
  job_clear(false);
  for (int k = 0; k < 4; k++) job_add(BARE_NAMES[k], 0);
  job_go(now);
  sw_ph = 1;
  sw_ms = now;
  return 0;
}

void Setup::sensor_end(uint8_t r, const char *text) {
  sw_res = r;
  snprintf(sw_msg, sizeof(sw_msg), "%s", text);
  sw_ph = 0;
  job_clear(false);
  c_active = false;
  rb_ph = 0;
  save_wanted = true;
}

void Setup::sensor_tick(uint32_t now) {
  float want[4], got[4];
  for (int k = 0; k < 4; k++) {
    int g = golden_index(BARE_NAMES[k]);
    if (g < 0) { sensor_end(R_FAIL, "the tested settings do not name the sensor's four"); return; }
    want[k] = sw_fitted ? GOLDEN[g].value : BARE_SET[k];
  }
  auto read_all = [&]() {
    for (int k = 0; k < 4; k++)
      if (!job_got(BARE_NAMES[k], &got[k])) return false;
    return true;
  };
  auto done = [&]() {
    Res &x = res[SU_SENSORS];
    bool passed = x.r == R_PASS || x.r == R_WARN;
    if (sw_fitted) {
      // the sensor is there now: it is checked (step 6) before the quad flies with it
      if (passed) memset(&x, 0, sizeof(x));
      sensor_end(R_PASS, "set up for the flow sensor: step 6 checks it before the quad flies with it");
    } else {
      if (passed) {
        x.r = R_WARN;
        x.when = epoch(now);
        snprintf(x.detail, sizeof(x.detail), "no flow sensor set up on this quad: it flies without position hold");
      }
      sensor_end(R_PASS, "set up without the flow sensor: it flies without position hold");
    }
  };
  switch (sw_ph) {
    case 1:                                // what the flight controller has now
      if (!job_done()) return;
      if (!read_all()) { sensor_end(R_FAIL, "the flight controller did not give its sensor settings: nothing was changed"); return; }
      {
        bool same = true;
        for (int k = 0; k < 4; k++)
          if (!same_value(got[k], want[k])) same = false;
        if (same) { done(); return; }      // it is so already
        uint8_t types[4];
        for (int k = 0; k < 4; k++) types[k] = job[job_find(BARE_NAMES[k])].type;
        job_clear(true);
        for (int k = 0; k < 4; k++)
          if (!same_value(got[k], want[k])) {
            note_backup(BARE_NAMES[k], got[k]);
            job_add(BARE_NAMES[k], want[k], types[k]);
          }
        set_dirty(D_SETTINGS, true);       // written and not yet checked after a restart: no take-off until it is
        job_go(now);
        sw_ph = 2;
        sw_ms = now;
      }
      break;
    case 2:                                // written: each one echoed as asked?
      if (!job_done()) return;
      for (int j = 0; j < jn; j++)
        if (job[j].st != J_GOT || !same_value(job[j].got, job[j].want)) {
          invalidate_from(SU_SETTINGS);   // the four are in doubt: step 2 looks at every setting again and puts them right
          sensor_end(R_FAIL, "the flight controller did not take the sensor settings: run step 2 again");
          return;
        }
      reboot_start(now);
      sw_ph = 3;
      sw_ms = now;
      break;
    case 3: {                              // the restart that makes them count
      int r = reboot_tick(now);
      if (!r) return;
      if (r < 0) {
        invalidate_from(SU_SETTINGS);
        sensor_end(R_FAIL, "the flight controller did not come back after its restart: run step 2 again");
        return;
      }
      job_clear(false);
      for (int k = 0; k < 4; k++) job_add(BARE_NAMES[k], 0);
      job_go(now);
      sw_ph = 4;
      sw_ms = now;
      break;
    }
    case 4:                                // read back
      if (!job_done()) return;
      if (!read_all()) {
        invalidate_from(SU_SETTINGS);
        sensor_end(R_FAIL, "the flight controller did not give its sensor settings after the restart: run step 2 again");
        return;
      }
      for (int k = 0; k < 4; k++)
        if (!same_value(got[k], want[k])) {
          invalidate_from(SU_SETTINGS);
          sensor_end(R_FAIL, "the flight controller did not keep the sensor settings: run step 2 again");
          return;
        }
      set_dirty(D_SETTINGS, false);
      done();
      break;
    default:
      sw_ph = 0;
      break;
  }
}

// ---------------------------------------------------------------- 1 connect
void Setup::tick_connect(uint32_t now) {
  if (ph == 0) {
    if (!link(now)) { say("No flight controller heard yet."); return; }
    if (pilot->fc.armed) { warn("The flight controller says its motors are on: wait until it is disarmed."); return; }
    if (!ident || !ident_done) {
      if (!ident && ident_tries >= 4 && now - ident_ms > 2500) {
        finish(R_FAIL, "the flight controller did not say what it runs (no answer to the banner request)", now);
        return;
      }
      say("Asking the flight controller what it is...");
      return;
    }
    if (!gate_ok()) {
      char d[110];
      snprintf(d, sizeof(d), "%s", gate_why());
      finish(R_FAIL, d, now);
      return;
    }
    say("Reading its settings...");
    audit_start(now);
    phase(1, now);
  } else if (ph == 1) {
    if (!job_done()) return;
    audit_take();
    char d[110];
    size_t ul = strlen(uid);
    snprintf(d, sizeof(d), "%s on %s%s%s", fw, board[0] ? board : "?", ul ? ", board ..." : "", ul > 4 ? uid + ul - 4 : uid);
    finish(R_PASS, d, now);
  }
}

// ---------------------------------------------------------------- 2 settings
void Setup::audit_start(uint32_t now) {
  job_clear(false);
  for (int i = 0; i < GOLDEN_N; i++) job_add(GOLDEN[i].name, GOLDEN[i].value);
  job_go(now);
}

void Setup::audit_take() {
  for (int i = 0; i < GOLDEN_N && i < jn; i++) {
    const JItem &it = job[i];
    if (it.st != J_GOT) {
      ist[i] = I_MISSING;
      continue;
    }
    igot[i] = it.got;
    itype[i] = it.type;
    ist[i] = classify(i, it.got);
  }
  // the battery script's levels: its whole 2S or 3S set counts as right (it sets them at every start)
  batt_cells_seen = 0;
  int idx[4];
  bool have = true;
  for (int k = 0; k < 4; k++) {
    idx[k] = golden_index(BATT_NAMES[k]);
    if (idx[k] < 0 || ist[idx[k]] == I_MISSING) have = false;
  }
  if (have) {
    for (int s = 0; s < 2; s++) {
      bool all = true;
      for (int k = 0; k < 4; k++)
        if (!same_value(igot[idx[k]], BATT_SET[s][k])) all = false;
      if (all) batt_cells_seen = s + 2;
    }
    if (batt_cells_seen)
      for (int k = 0; k < 4; k++) ist[idx[k]] = I_SAME;
  }
  // no flow and range sensor set up: the whole set of four counts as right, and only the whole set
  bare_seen = false;
  bool all = true;
  for (int k = 0; k < 4; k++) {
    idx[k] = golden_index(BARE_NAMES[k]);
    if (idx[k] < 0 || ist[idx[k]] == I_MISSING || !same_value(igot[idx[k]], BARE_SET[k])) all = false;
  }
  if (all) {
    bare_seen = true;
    for (int k = 0; k < 4; k++) ist[idx[k]] = I_SAME;
  }
}

int Setup::count_card(int card, int what) const {
  int n = 0;
  for (int i = 0; i < GOLDEN_N; i++) {
    if (card >= 0 && GOLDEN[i].card != card) continue;
    if (what < 0 || ist[i] == what) n++;
  }
  return n;
}

void Setup::note_backup(const char *name, float old) {
  if (!bak_n) {
    bak_n = snprintf(bak, sizeof(bak), "# HF150 set-up page: values before it changed them. Board %s.\n"
                     "# Loading this file (Mission Planner: Load from file, Write) puts them back.\n",
                     uid[0] ? uid : "unknown");
    if (bak_n < 0 || bak_n >= (int)sizeof(bak)) bak_n = 0;
  }
  char key[24];
  snprintf(key, sizeof(key), "\n%s,", name);
  if (strstr(bak, key)) return;           // the first value it ever had before this page is the one kept
  char line[48];
  int k = snprintf(line, sizeof(line), "%s,%.7g\n", name, (double)old);
  if (k > 0 && bak_n + k < (int)sizeof(bak)) {
    memcpy(bak + bak_n, line, (size_t)k + 1);
    bak_n += k;
    save_wanted = true;
  }
}

void Setup::write_card(int card, uint32_t now) {
  job_clear(true);
  for (int i = 0; i < GOLDEN_N; i++) {
    if (card >= 0 && GOLDEN[i].card != card) continue;
    if (ist[i] != I_DIFF && ist[i] != I_WFAIL) continue;   // (one not on the board yet comes after the restart)
    note_backup(GOLDEN[i].name, igot[i]);
    job_add(GOLDEN[i].name, GOLDEN[i].value, itype[i]);
  }
  set_card = card;
  if (!jn) return;
  set_dirty(D_SETTINGS, true);
  set_wrote = true;
  job_go(now);
}

void Setup::take_writes() {
  for (int j = 0; j < jn; j++) {
    int i = golden_index(job[j].name);
    if (i < 0) continue;
    if (job[j].st == J_GOT) {
      igot[i] = job[j].got;
      ist[i] = same_value(job[j].got, job[j].want) ? I_WROTE : I_WFAIL;
    } else {
      ist[i] = I_MISSING;
    }
  }
}

void Setup::verify_done(uint32_t now) {
  int bad = 0;
  char list[90] = "";
  size_t o = 0;
  for (int i = 0; i < GOLDEN_N; i++) {
    if (ist[i] == I_SAME) continue;
    bad++;
    if (o < sizeof(list) - 20) o += (size_t)snprintf(list + o, sizeof(list) - o, "%s%s", o ? ", " : "", GOLDEN[i].name);
  }
  char d[110];
  if (!bad) {
    set_dirty(D_SETTINGS, false);
    snprintf(d, sizeof(d), "every setting saved, and confirmed by the flight controller after its restart%s",
             batt_cells_seen == 3 ? " (battery levels set for a 3S pack)" : "");
    finish(R_PASS, d, now);
  } else {
    snprintf(d, sizeof(d), "%d settings did not take: %s", bad, list);
    finish(R_FAIL, d, now);
  }
}

void Setup::tick_settings(uint32_t now) {
  switch (ph) {
    case 0:                                // reading every tested setting
      if (!job_done()) return;
      audit_take();
      phase(1, now);
      break;
    case 1:                                // the person writes the cards, then asks for the restart and check
      break;
    case 2:                                // writing one card (or all that is left)
      if (!job_done()) return;
      take_writes();
      if (set_card >= 0) {                 // the card is done when nothing on it was refused
        bool refused = false;
        for (int i = 0; i < GOLDEN_N; i++)
          if (GOLDEN[i].card == set_card && ist[i] == I_WFAIL) refused = true;
        if (!refused) set_done = (uint8_t)(set_done | (1u << set_card));
      }
      if (set_apply) {
        set_apply = false;
        reboot_start(now);
        phase(3, now);
      } else {
        phase(1, now);
      }
      break;
    case 3: {                              // restarting, so that what was written takes effect
      int r = reboot_tick(now);
      if (!r) return;
      if (r < 0) { finish(R_FAIL, "the flight controller did not come back after its restart", now); return; }
      audit_start(now);
      phase(4, now);
      break;
    }
    case 4:                                // reading again; writing what only exists now
      if (!job_done()) return;
      audit_take();
      job_clear(true);
      for (int i = 0; i < GOLDEN_N; i++) {
        if (ist[i] != I_DIFF && ist[i] != I_WFAIL) continue;
        note_backup(GOLDEN[i].name, igot[i]);
        job_add(GOLDEN[i].name, GOLDEN[i].value, itype[i]);
      }
      if (!jn) { verify_done(now); return; }
      set_dirty(D_SETTINGS, true);
      job_go(now);
      phase(5, now);
      break;
    case 5:
      if (!job_done()) return;
      take_writes();
      reboot_start(now);
      phase(6, now);
      break;
    case 6: {                              // the second restart
      int r = reboot_tick(now);
      if (!r) return;
      if (r < 0) { finish(R_FAIL, "the flight controller did not come back after its second restart", now); return; }
      audit_start(now);
      phase(7, now);
      break;
    }
    case 7:                                // every one read back
      if (!job_done()) return;
      audit_take();
      verify_done(now);
      break;
    default:
      break;
  }
}

// ---------------------------------------------------------------- 3 which way is up
void Setup::tick_tilt(uint32_t now) {
  float r = 0, p = 0, sd = 0;
  int n = 0;
  switch (ph) {
    case 0:                                // waiting for "go"
      break;
    case 1:                                // level and still, by the board's own reading
    case 3:
      if (!att_window(now, 1000, &r, &p, &sd, &n) || n < 5) { say("No attitude readings from the flight controller."); break; }
      if (ph == 1 ? (fabsf(r) <= 12 && fabsf(p) <= 12 && sd <= 2) : (fabsf(r - tl_r) <= 8 && fabsf(p - tl_p) <= 8 && sd <= 2)) {
        if (ph == 1) { tl_r = r; tl_p = p; }
        tb_r = r;
        tb_p = p;
        t_dr = t_dp = 0;
        t_hold = 0;
        phase(ph + 1, now);
        break;
      }
      say("Hold it level and still (it reads roll %+.0f, pitch %+.0f).", r, p);
      if (now - ph_ms > 45000) finish(R_FAIL, "it never read level and still", now);
      break;
    case 2:                                // nose (camera end) down
    case 4: {                              // right side down
      if (!att_window(now, 500, &r, &p, &sd, &n) || n < 3) break;
      float dr = r - tb_r, dp = p - tb_p;
      if (fabsf(dr) + fabsf(dp) > fabsf(t_dr) + fabsf(t_dp)) { t_dr = dr; t_dp = dp; }
      float big = fabsf(dr) > fabsf(dp) ? fabsf(dr) : fabsf(dp);
      if (big < 15) {
        t_hold = 0;
        if (now - ph_ms > 45000) finish(R_FAIL, "no tilt of 15 degrees or more was seen", now);
        break;
      }
      if (!t_hold) { t_hold = now; break; }
      if (now - t_hold < 500) break;
      bool nose = (ph == 2);
      bool ok = nose ? (dp <= -15 && fabsf(dr) <= 12) : (dr >= 15 && fabsf(dp) <= 12);
      float *rec = nose ? t_nose : t_right;
      rec[0] = dr;
      rec[1] = dp;
      if (ok) {
        t_tries = 0;
        if (nose) { phase(3, now); say("Nose down reads nose down."); }
        else finish(R_PASS, "nose down reads nose down, right side down reads right side down", now);
        break;
      }
      const char *seen = nose ? (dp >= 15 ? "nose UP" : (dr >= 15 ? "right side down" : (dr <= -15 ? "left side down" : "a mix of both")))
                              : (dr <= -15 ? "LEFT side down" : (dp >= 15 ? "nose up" : (dp <= -15 ? "nose down" : "a mix of both")));
      if (++t_tries >= 2) {
        char d[110];
        snprintf(d, sizeof(d), "%s read as %s twice: the flight controller sits a different way round from the other quads",
                 nose ? "nose down" : "right side down", seen);
        finish(R_FAIL, d, now);
        break;
      }
      warn("That read as %s. Back to level, then make only that one movement and hold it.", seen);
      tb_r = tb_p = 0;
      phase(ph == 2 ? 1 : 3, now);
      break;
    }
    default:
      break;
  }
}

// ---------------------------------------------------------------- 4 accelerometer
// Hands-on only: the person lays the quad on its six sides in turn, and each position is checked
// against the board's own accelerometer (it must lie that way, and be still). Nothing is sent to the
// board's calibration and nothing is written: it keeps the calibration it has. First, that calibration
// itself is looked at: a board where it looks never done, or out of bounds, is refused.
void Setup::tick_accel(uint32_t now) {
  switch (ph) {
    case 0: {                              // the board's own calibration, read
      if (!job_done()) return;
      bool have1 = true, have2 = true;
      for (int i = 0; i < 6; i++) {
        float v = 0;
        if (job_got(ACC_NAMES[i], &v)) a_before[i] = v;
        else have1 = false;
        if (job_got(ACC2_NAMES[i], &v)) a_before2[i] = v;
        else have2 = false;
      }
      job_clear(false);
      a_have2 = have2;
      if (!have1) {
        finish(R_FAIL, "the flight controller did not answer about its accelerometer: start this step again", now);
        return;
      }
      bool bad = false;
      for (int imu = 0; imu < (have2 ? 2 : 1); imu++) {
        const float *c = imu ? a_before2 : a_before;
        bool never = c[0] == 0.0f && c[1] == 0.0f && c[2] == 0.0f && c[3] == 1.0f && c[4] == 1.0f && c[5] == 1.0f;
        for (int k = 3; k < 6; k++)
          if (!(c[k] >= ACC_SCALE_MIN && c[k] <= ACC_SCALE_MAX)) bad = true;
        if (never) bad = true;
      }
      if (bad) {
        finish(R_FAIL, "this flight controller's accelerometer is not ready for flight: ask an instructor", now);
        return;
      }
      a_pos = 1;
      a_asked = (uint8_t)(1u << 1);
      phase(3, now);
      break;
    }
    case 3:                                // asking for position a_pos: waiting for "take" (the page lights it when the quad lies so, still)
      if (now - ph_ms > 180000) finish(R_FAIL, "nothing happened for three minutes: start this step again", now);
      break;
    case 4: {                              // taken: a moment held still, then the next position
      float mean[3], spread = 0, gyro = 0, share = 0;
      int n = 0, axis = -1, sign = 0;
      if (imu_window(now, 600, mean, &spread, &gyro, &n) && n >= 5) {
        pose_of(mean[0], mean[1], mean[2], &axis, &sign, &share);
        if (gyro > 4.0f || spread > 0.08f || axis != ACAL_AXIS[a_pos] || sign != ACAL_SIGN[a_pos] || share < 0.80f) {
          a_taken = (uint8_t)(a_taken & ~(1u << a_pos));
          warn("It moved. Lay it %s again, let go, and take it again.", ACAL_NAME[a_pos]);
          phase(3, now);
          break;
        }
      }
      if (now - ph_ms < 1200) return;
      if (a_pos >= 6) {
        finish(R_PASS, "all six sides, each one held still", now);
        return;
      }
      a_pos++;
      a_asked = (uint8_t)(a_asked | (1u << a_pos));
      msg[0] = 0;
      phase(3, now);
      break;
    }
    default:
      break;
  }
}

// ---------------------------------------------------------------- 5 level
void Setup::tick_level(uint32_t now) {
  float mean[3], spread = 0, gyro = 0;
  int n = 0;
  switch (ph) {
    case 0:                                // the trim it has now
      if (!job_done()) return;
      job_got("AHRS_TRIM_X", &l_trim0[1]);
      job_got("AHRS_TRIM_Y", &l_trim0[0]);
      phase(1, now);
      break;
    case 1:                                // waiting for "go": standing on the table
    case 3:                                // waiting for "go": turned half round
    case 5:                                // waiting for "accept" or "go" (start again)
      break;
    case 2:                                // measuring, first way round
    case 4: {                              // measuring, second way round
      if (!imu_window(now, 1000, mean, &spread, &gyro, &n) || n < 10) {
        say("Waiting for accelerometer readings...");
        if (now - ph_ms > 15000) { finish(R_FAIL, "no accelerometer readings from the flight controller", now); }
        break;
      }
      if (gyro > 3.0f || spread > 0.04f) {
        l_still = 0;
        say("Hands off: it must stand still.");
        if (now - ph_ms > 30000) finish(R_FAIL, "it never stood still", now);
        break;
      }
      if (!l_still) { l_still = now; break; }
      if (now - l_still < 2000) { say("Measuring... keep it still."); break; }
      imu_window(now, 2000, mean, &spread, &gyro, &n);
      float pu, rd;
      board_tilt(mean[0], mean[1], mean[2], &pu, &rd);
      float r = 0, p = 0, sd = 0, yaw = 0;
      int an = 0;
      bool have_yaw = att_window(now, 1000, &r, &p, &sd, &an) && an > 0;
      if (have_yaw) yaw = att[(att_i + ATTS - 1) % ATTS].y;
      l_still = 0;
      if (ph == 2) {
        l_m1[0] = pu * R2D;
        l_m1[1] = rd * R2D;
        l_yaw1 = yaw;
        l_have_yaw = have_yaw;
        l_turn = 0;
        say("Got it. Now turn it half round on the same spot, camera the other way.");
        phase(3, now);
        break;
      }
      // turned half round? by the gyro (and, where it follows, by the heading too)
      float turned = fabsf(l_turn);
      if (l_have_yaw && have_yaw && fabsf(wrap180(yaw - l_yaw1)) > turned) turned = fabsf(wrap180(yaw - l_yaw1));
      if (turned < 120 || turned > 240) {
        warn("It has turned %.0f degrees: turn it half round on the same spot, so that the camera points the other way.", turned);
        phase(3, now);
        break;
      }
      l_m2[0] = pu * R2D;
      l_m2[1] = rd * R2D;
      // turning it round reverses a table's slope but not the board's own tilt in its frame
      for (int k = 0; k < 2; k++) {
        l_b[k] = 0.5f * (l_m1[k] + l_m2[k]);
        l_t[k] = 0.5f * (l_m1[k] - l_m2[k]);
      }
      float table = fabsf(l_t[0]) > fabsf(l_t[1]) ? fabsf(l_t[0]) : fabsf(l_t[1]);
      float off = fabsf(l_b[0]) > fabsf(l_b[1]) ? fabsf(l_b[0]) : fabsf(l_b[1]);
      if (table > 1.5f) {
        warn("The table slopes %.1f degrees: too much to tell. Use a flatter table or the floor, and start again.", table);
        phase(1, now);
        break;
      }
      if (off > 4.0f) {
        char d[110];
        snprintf(d, sizeof(d), "the flight controller sits %.1f degrees off square (nose up %+.1f, right down %+.1f): re-seat it",
                 off, l_b[0], l_b[1]);
        finish(R_FAIL, d, now);
        break;
      }
      if (off > 2.5f && !l_accepted) {
        warn("The flight controller sits %.1f degrees off square. Better: re-seat it and measure again. Or carry on.", off);
        phase(5, now);
        break;
      }
      phase(6, now);
      break;
    }
    case 6: {                              // the result (hands-on only: measured, and no trim is written)
      float off = fabsf(l_b[0]) > fabsf(l_b[1]) ? fabsf(l_b[0]) : fabsf(l_b[1]);
      float table = fabsf(l_t[0]) > fabsf(l_t[1]) ? fabsf(l_t[0]) : fabsf(l_t[1]);
      char d[110];
      snprintf(d, sizeof(d), "board %.1f deg off square (nose up %+.1f, right down %+.1f), table %.1f deg", off, l_b[0], l_b[1], table);
      finish(off > 2.5f ? R_WARN : R_PASS, d, now);
      break;
    }
    default:
      break;
  }
}

// ---------------------------------------------------------------- 6 sensors
void Setup::tick_sensors(uint32_t now) {
  // A quad set up without the sensor has nothing under it to check: said plainly, and the step is passed.
  if (pilot && pilot->no_sensor(now)) {
    finish(R_WARN, "no flow sensor set up on this quad: it flies without position hold", now);
    return;
  }
  if (ph == 0 || ph == 2) return;          // waiting for "go" (before a part, or after one)
  if (s_sub == 0) {                        // the height sensor, lifted and set down
    bool fresh = rng_ms && now - rng_ms < 1000;
    if (fresh) {
      if (rng_cm > s_top) s_top = rng_cm;
      if (rng_cm >= 35) s_high = true;
      if (s_high && rng_cm <= 15) s_low = true;
    }
    if (s_high && s_low) {
      s_ok[0] = R_PASS;
      snprintf(s_why[0], sizeof(s_why[0]), "lifted to %d cm and back to %d cm", s_top, rng_cm);
      phase(2, now);
    } else if (now - ph_ms > 60000) {
      s_ok[0] = R_FAIL;
      snprintf(s_why[0], sizeof(s_why[0]), "%s", !rng_ms ? "no readings from the height sensor"
                                                         : (s_high ? "never read below 15 cm again" : "never read above 35 cm"));
      phase(2, now);
    }
  } else if (s_sub == 1) {                 // the flow sensor against the gyro
    if (flow_ms && flow_ms != s_flow_last) {
      s_flow_last = flow_ms;
      if (flow_q >= 40) s_fit.add(flow_b[0], flow_b[1], flow_f[0], flow_f[1]);
    }
    if (s_fit.roll_n >= 40 && s_fit.pitch_n >= 40) {
      float ang = s_fit.angle_deg(), ag = s_fit.agree(), sc = s_fit.scale();
      bool ok = fabsf(ang) <= 30 && ag >= 0.6f && sc >= 0.5f && sc <= 2.0f;
      s_ok[1] = ok ? R_PASS : R_FAIL;
      if (ok) snprintf(s_why[1], sizeof(s_why[1]), "flow follows the gyro: off by %+.0f deg, agreement %.2f", ang, ag);
      else if (fabsf(ang) >= 150) snprintf(s_why[1], sizeof(s_why[1]), "the flow sensor is turned half round (%+.0f deg)", ang);
      else if (fabsf(ang) >= 60) snprintf(s_why[1], sizeof(s_why[1]), "the flow sensor is turned a quarter turn (%+.0f deg)", ang);
      else snprintf(s_why[1], sizeof(s_why[1]), "flow and gyro disagree (%+.0f deg, agreement %.2f, scale %.2f)", ang, ag, sc);
      phase(2, now);
    } else if (now - ph_ms > 60000) {
      s_ok[1] = R_FAIL;
      snprintf(s_why[1], sizeof(s_why[1]), "%s", !flow_ms ? "no readings from the flow sensor"
               : (s_fit.n < 20 ? "it saw too little: more light, a patterned floor, swing it more" : "not enough swinging in both directions"));
      phase(2, now);
    }
  } else {                                 // standing on the floor
    if (ph == 1) {                         // first it must stand still
      float r = 0, p = 0, sd = 0;
      int n = 0;
      if (att_window(now, 1000, &r, &p, &sd, &n) && n >= 5 && sd < 0.5f) {
        f_rn = f_rgood = f_en = f_epos = f_fn = f_false = f_an = 0;
        f_rsum = 0;
        f_amin[0] = f_amin[1] = 1e9f;
        f_amax[0] = f_amax[1] = -1e9f;
        f_asum[0] = f_asum[1] = 0;
        f_x[0] = f_y[0] = 1e9f;
        f_x[1] = f_y[1] = -1e9f;
        f_last_ekf = f_last_rng = f_last_flow = f_last_att = 0;
        phase(3, now);
      } else if (now - ph_ms > 20000) {
        s_ok[2] = R_FAIL;
        snprintf(s_why[2], sizeof(s_why[2]), "it never stood still");
        phase(2, now);
      }
      return;
    }
    const Telemetry &f = pilot->fc;
    if (rng_ms && rng_ms != f_last_rng) {
      f_last_rng = rng_ms;
      f_rn++;
      f_rsum += rng_cm;
      if (rng_cm >= rng_min && rng_cm <= rng_max) f_rgood++;
    }
    if (f.ekf_ms && f.ekf_ms != f_last_ekf) {
      f_last_ekf = f.ekf_ms;
      f_en++;
      if (f.ekf_flags & (mav::EKF_POS_HORIZ_REL | mav::EKF_PRED_POS_HORIZ_REL)) f_epos++;
    }
    if (flow_ms && flow_ms != f_last_flow) {
      f_last_flow = flow_ms;
      f_fn++;
      if (sqrtf(flow_f[0] * flow_f[0] + flow_f[1] * flow_f[1]) > 4.0f) f_false++;
    }
    const Att &a = att[(att_i + ATTS - 1) % ATTS];
    if (a.ms && a.ms != f_last_att) {
      f_last_att = a.ms;
      f_an++;
      float v[2] = {a.r, a.p};
      for (int k = 0; k < 2; k++) {
        f_asum[k] += v[k];
        if (v[k] < f_amin[k]) f_amin[k] = v[k];
        if (v[k] > f_amax[k]) f_amax[k] = v[k];
      }
      if (f.x < f_x[0]) f_x[0] = f.x;
      if (f.x > f_x[1]) f_x[1] = f.x;
      if (f.y < f_y[0]) f_y[0] = f.y;
      if (f.y > f_y[1]) f_y[1] = f.y;
    }
    if (now - ph_ms < 6000) return;
    float good = f_rn ? 100.0f * f_rgood / f_rn : 0, pos = f_en ? 100.0f * f_epos / f_en : 0;
    float fals = f_fn ? 100.0f * f_false / f_fn : 0;
    float mr = f_an ? f_asum[0] / f_an : 0, mp = f_an ? f_asum[1] / f_an : 0;
    float swing = f_an ? ((f_amax[0] - f_amin[0]) > (f_amax[1] - f_amin[1]) ? f_amax[0] - f_amin[0] : f_amax[1] - f_amin[1]) : 0;
    float ran = (f_x[1] > f_x[0]) ? sqrtf((f_x[1] - f_x[0]) * (f_x[1] - f_x[0]) + (f_y[1] - f_y[0]) * (f_y[1] - f_y[0])) : 0;
    bool ok = f_rn > 10 && good >= 99 && f_en > 5 && pos >= 95 && fals <= 5 && fabsf(mr) <= 8 && fabsf(mp) <= 8 && swing <= 3 && ran <= 1.5f;
    s_ok[2] = ok ? R_PASS : R_FAIL;
    if (ok) snprintf(s_why[2], sizeof(s_why[2]), "range %.0f cm counted good, position estimate %.0f %%", f_rn ? f_rsum / f_rn : 0.0f, pos);
    else if (f_rn <= 10 || good < 99) snprintf(s_why[2], sizeof(s_why[2]), "range not counted good standing here (%.0f %% of readings)", good);
    else if (f_en <= 5 || pos < 95) snprintf(s_why[2], sizeof(s_why[2]), "no steady position estimate standing here (%.0f %%)", pos);
    else if (fals > 5) snprintf(s_why[2], sizeof(s_why[2]), "the flow sensor reports a false movement: lift it, set it down, again");
    else snprintf(s_why[2], sizeof(s_why[2]), "standing still it does not read level and still (roll %+.0f, pitch %+.0f, swing %.1f)", mr, mp, swing);
    phase(2, now);
  }
  // All three passed: the step's result. One that failed stays open, so that only that part is
  // done again (its Again button); the page says what was wrong with it.
  if (ph == 2 && s_ok[0] == R_PASS && s_ok[1] == R_PASS && s_ok[2] == R_PASS)
    finish(R_PASS, "height, flow and floor checks passed", now);
  else if (ph == 2 && s_ok[0] && s_ok[1] && s_ok[2])
    warn("Not all three are right yet: do the one marked with a cross again.");
}

// ---------------------------------------------------------------- 7 battery
void Setup::tick_battery(uint32_t now) {
  float v = pilot->fc.volt;
  switch (ph) {
    case 0:                                // waiting for a pack
      if (v >= V_NONE && v <= 30.0f) {
        if (!b_pack_ms) b_pack_ms = now;
        job_clear(false);
        for (int k = 0; k < 4; k++) job_add(BATT_NAMES[k], 0);
        job_add("BATT_VOLT_MULT", 0);
        job_go(now);
        phase(1, now);
      } else {
        say("Plug in the battery (propellers off).");
      }
      break;
    case 1:                                // the levels the battery script set
      if (!job_done()) return;
      for (int k = 0; k < 4; k++) job_got(BATT_NAMES[k], &b_lev[k]);
      job_got("BATT_VOLT_MULT", &b_mult);
      b_cells = 0;
      for (int s = 0; s < 2; s++) {
        bool all = true;
        for (int k = 0; k < 4; k++)
          if (!same_value(b_lev[k], BATT_SET[s][k])) all = false;
        if (all) b_cells = s + 2;
      }
      b_want = (v >= V_MIN2 && v < V_SPLIT) ? 2 : ((v >= V_SPLIT && v <= V_MAX3) ? 3 : 0);
      if (!b_want) {
        char d[110];
        snprintf(d, sizeof(d), "the board reads %.2f V: not a 2S or 3S pack", v);
        finish(R_FAIL, d, now);
        return;
      }
      if (b_cells != b_want && now - b_pack_ms < 15000) {   // the script takes a few seconds after a pack goes in
        say("Waiting for the battery script to recognise the pack...");
        phase(4, now);
        return;
      }
      text_mark = text_n;
      cmd(mav::CMD_RUN_PREARM_CHECKS, 0, 0, 0, 0, 0, 0, 0, 2, 1500);
      phase(2, now);
      break;
    case 2:                                // the flight controller's own word on the pack
      if (c_active || now - ph_ms < 3500) return;
      n_pre = texts_since(text_mark, "PreArm", pre, 6);
      {
        int msci = 0;
        for (int i = 0; i < n_pre; i++)
          if (strstr(pre[i], "MSCI") || strstr(pre[i], "attery")) msci = i + 1;
        char d[110];
        if (b_cells != b_want) {
          snprintf(d, sizeof(d), "the board reads %.2f V (%dS) but holds the levels of %s: the battery script has not recognised the pack",
                   v, b_want, b_cells ? (b_cells == 2 ? "2S" : "3S") : "no pack it knows");
          b_ok = false;
        } else if (msci) {
          snprintf(d, sizeof(d), "%dS pack, but: %s", b_want, pre[msci - 1]);
          b_ok = false;
        } else {
          snprintf(d, sizeof(d), "%dS pack at %.2f V, recognised by the battery script", b_want, v);
          b_ok = true;
        }
        strncpy(b_detail, d, sizeof(b_detail) - 1);
        b_detail[sizeof(b_detail) - 1] = 0;
      }
      phase(3, now);
      break;
    case 3:                                // shown: the person may check it against a meter, then "go"
      break;
    case 4:                                // waiting a moment, then reading the levels again
      if (now - ph_ms >= 2000) phase(0, now);
      break;
    default:                               // (hands-on only: a meter's reading is compared, the voltage scale never changed)
      break;
  }
}

// ---------------------------------------------------------------- 8 motors
void Setup::stop_motors() {
  if (!pilot) return;
  // Only when a test may be running: a spin of ours, or the board saying "armed" (during a set-up step
  // only the motor test arms it). Sent with nothing running, this would itself start a test of no
  // length, and the board would report "armed" for a moment.
  if (sp_on || pilot->fc.armed) {
    mav::Msg m;                            // ArduPilot's motor test with no time left ends at once
    mav::make_command_long(&m, pilot->fc.sysid, pilot->fc.compid, mav::CMD_DO_MOTOR_TEST, 1, 0, 0, 0, 1);
    send(m);
  }
  sp_on = false;
}

const char *Setup::spin(int test_no, float pct, float seconds, uint32_t now) {
  if (sp_on) return "a motor is still turning";
  if (!link(now)) return "no flight controller";
  if (pilot->fc.armed) return "the flight controller says it is armed: wait a moment";
  if (!m_props || now - m_props > 600000) return "first confirm that all four propellers are off";
  if (pilot->fc.volt < 5.0f || pilot->fc.volt > 30.0f) return "no battery: the motors cannot turn";
  if (test_no < 1 || test_no > 4 || pct > 15.0f || seconds > 3.0f) return "outside the motor test's limits";
  {
    float r = 0, p = 0, sd = 0;
    int n = 0;
    if (att_window(now, 500, &r, &p, &sd, &n) && n >= 2 && (fabsf(r) > 15.0f || fabsf(p) > 15.0f))
      return "put it back on the table, standing level, first";
  }
  cmd(mav::CMD_DO_MOTOR_TEST, (float)test_no, 0 /* throttle in percent */, pct, seconds, 1, 0, 0, 1, 1500);
  text_mark = text_n;                      // a refusal comes with the board's reason, after this
  sp_on = true;
  sp_acked = false;
  sp_test = test_no;
  sp_ms = now;
  sp_len = (uint32_t)(seconds * 1000);
  for (int i = 0; i < 4; i++) { sp_peak[i] = 0; sp_sum[i] = 0; sp_cnt[i] = 0; }
  err[0] = 0;
  return 0;
}

void Setup::spin_tick(uint32_t now) {
  if (sp_on) {
    if (!sp_acked && !c_active && c_res != -1) {
      if (c_res == mav::RESULT_ACCEPTED) {
        sp_acked = true;
      } else {
        sp_on = false;
        sp_end = now;
        char t[1][51];
        int n = texts_since(text_mark, "Motor Test", t, 1);
        snprintf(err, sizeof(err), "The flight controller refused the motor test%s%s", n ? ": " : (c_res == -2 ? ": no answer" : ""), n ? t[0] : "");
        return;
      }
    }
    if (now - sp_ms > sp_len + 700) {
      sp_on = false;
      sp_end = now;
      sp_check = now + 3000;
    }
    return;
  }
  // a few seconds after a spin the board must report disarmed again
  if (sp_check && (int32_t)(now - sp_check) >= 0) {
    sp_check = 0;
    if (pilot->fc.armed && link(now)) {
      stop_motors();
      sp_alarm = true;
      snprintf(err, sizeof(err), "THE FLIGHT CONTROLLER STILL SAYS ARMED AFTER THE MOTOR TEST. PULL THE BATTERY NOW.");
    }
  }
}

void Setup::tilt_reset(uint32_t now) {
  float sd = 0;
  int n = 0;
  if (!att_window(now, 500, &m_br, &m_bp, &sd, &n) || n < 2) m_br = m_bp = 0;
  m_dr = m_dp = 0;
  m_tc = m_tcand = -1;
  m_th = 0;
}

void Setup::tilt_tick(uint32_t now) {
  float r = 0, p = 0, sd = 0;
  int n = 0;
  if (!att_window(now, 400, &r, &p, &sd, &n) || n < 2) return;
  m_dr = r - m_br;
  m_dp = p - m_bp;
  int c = corner_of_tilt(m_dr, m_dp);
  if (c < 0) { m_tcand = -1; return; }
  if (c != m_tcand) { m_tcand = c; m_th = now; return; }
  if (now - m_th >= 600) m_tc = c;          // held toward that corner for 0.6 s: that is the one
}

int Setup::output_of_corner(int corner) const {
  for (int o = 0; o < 4; o++)
    if (m_newfn[o] == 32 + CORNER_MOTOR[corner]) return o;
  return -1;
}

void Setup::tick_motors(uint32_t now) {
  bool fn_ok;
  switch (ph) {
    case 0:                                // what the outputs are set to now
      if (!job_done()) return;
      {
        float v = 0;
        for (int o = 0; o < 4; o++) m_fn[o] = (uint8_t)(job_got(SERVO_FN[o], &v) ? v : 0);
        m_rv = job_got("SERVO_BLH_RVMASK", &v) ? (uint32_t)v : 0;
        if (job_got("MOT_SPIN_ARM", &v)) m_arm = v;
        if (job_got("SERVO_BLH_BDMASK", &v)) m_bd = v;
        m_out = job_got("FRAME_TYPE", &v) && same_value(v, FRAME_TYPE_OUT);
        m_pct = floorf(m_arm * 100.0f + 1.5f);
        if (m_pct < 5) m_pct = 5;
        if (m_pct > 12) m_pct = 12;
        for (int o = 0; o < 4; o++) m_newfn[o] = m_fn[o];
        m_newrv = m_rv;
      }
      phase(m_after_apply ? 11 : 1, now);
      if (m_after_apply) {
        m_after_apply = false;
        for (int o = 0; o < 4; o++)
          if (m_fn[o] != m_newfn_want[o]) { finish(R_FAIL, "the flight controller did not keep the new motor order", now); return; }
        if ((m_rv & 15u) != (m_newrv_want & 15u)) { finish(R_FAIL, "the flight controller did not keep the new motor directions", now); return; }
        m_k = 0;
        say("Now each motor in ArduPilot's own order. Say whether it is the one named, turning the way named.");
      }
      break;
    case 1:                                // waiting for "propellers off" and the battery
      fn_ok = true;
      for (int o = 0; o < 4; o++)
        for (int q = 0; q < 4; q++)
          if (o != q && m_fn[o] == m_fn[q]) fn_ok = false;
      for (int o = 0; o < 4; o++)
        if (!motor_test_number(m_fn[o])) fn_ok = false;
      if (!fn_ok) {                        // a muddle on the outputs: back to the standard order first
        job_clear(true);
        for (int o = 0; o < 4; o++) {
          note_backup(SERVO_FN[o], m_fn[o]);
          job_add(SERVO_FN[o], (float)(33 + o));
        }
        set_dirty(D_MOTORS, true);
        job_go(now);
        phase(2, now);
        say("Putting the motor outputs back in the standard order first...");
        break;
      }
      if (!m_props) { say("Take all four propellers off, then confirm it below."); break; }
      if (pilot->fc.volt < 5.0f) { say("Plug in the battery: the motors cannot turn without it."); break; }
      m_o = 0;
      for (int i = 0; i < 4; i++) m_have[i] = false;
      msg[0] = 0;
      phase(3, now);
      break;
    case 2:                                // writing the standard order, then a restart
      if (!job_done()) return;
      reboot_start(now);
      phase(20, now);
      break;
    case 20: {
      int r = reboot_tick(now);
      if (!r) return;
      if (r < 0) { finish(R_FAIL, "the flight controller did not come back after its restart", now); return; }
      {
        uint32_t props = m_props;          // a confirmation given stays good, and none is made up
        begin(SU_MOTORS, now);             // read everything again
        m_props = props;
      }
      return;
    }
    case 3:                                // FIND: waiting for "spin" on output m_o
    case 4:                                // FIND: spinning
      if (ph == 4 && !sp_on) {
        for (int i = 0; i < 4; i++) m_peak_last[i] = sp_peak[i];
        if (!err[0]) tilt_reset(now);
        phase(err[0] ? 3 : 5, now);
      }
      break;
    case 5:                                // FIND: the person tips the quad toward the motor that turned, then says which way
      tilt_tick(now);
      break;
    case 6: {                              // the plan from the four answers
      const char *why = 0;
      if (!motor_plan(m_corner, m_cw, m_rv, m_out, m_newfn_want, &m_newrv_want, &why)) {
        warn("%s. Let's look at each output again.", why);
        m_o = 0;
        for (int i = 0; i < 4; i++) m_have[i] = false;
        phase(3, now);
        break;
      }
      bool change = (m_newrv_want != m_rv);
      for (int o = 0; o < 4; o++)
        if (m_newfn_want[o] != m_fn[o]) change = true;
      if (!change) {
        for (int o = 0; o < 4; o++) m_newfn[o] = m_fn[o];
        m_newrv = m_rv;
        m_k = 0;
        say("Order and directions are already right. Now each motor in ArduPilot's own order.");
        phase(11, now);
        break;
      }
      job_clear(true);
      for (int o = 0; o < 4; o++)
        if (m_newfn_want[o] != m_fn[o]) {
          note_backup(SERVO_FN[o], m_fn[o]);
          job_add(SERVO_FN[o], (float)m_newfn_want[o]);
        }
      if (m_newrv_want != m_rv) {
        note_backup("SERVO_BLH_RVMASK", (float)m_rv);
        job_add("SERVO_BLH_RVMASK", (float)m_newrv_want);
      }
      set_dirty(D_MOTORS, true);
      job_go(now);
      say("Putting the order and directions right in the settings...");
      phase(7, now);
      break;
    }
    case 7:                                // written: a restart, so that the ESC takes the new directions
      if (!job_done()) return;
      for (int j = 0; j < jn; j++)
        if (job[j].st != J_GOT || !same_value(job[j].got, job[j].want)) {
          finish(R_FAIL, "the flight controller did not take the new motor settings", now);
          return;
        }
      reboot_start(now);
      phase(8, now);
      break;
    case 8: {
      int r = reboot_tick(now);
      if (!r) return;
      if (r < 0) { finish(R_FAIL, "the flight controller did not come back after its restart", now); return; }
      uint32_t props = m_props;
      begin(SU_MOTORS, now);               // read everything again, then CHECK
      m_props = props;
      m_after_apply = true;
      return;
    }
    case 11:                               // CHECK: waiting for "spin" on test number m_k + 1
    case 12:                               // CHECK: spinning
      if (ph == 12 && !sp_on) {
        for (int i = 0; i < 4; i++) m_peak_last[i] = sp_peak[i];
        if (err[0]) { phase(11, now); break; }
        int o = output_of_corner(m_k);
        if (o >= 0 && sp_cnt[o]) m_chk_rpm[m_k] = (uint16_t)(sp_sum[o] / sp_cnt[o]);
        tilt_reset(now);
        phase(13, now);
      }
      break;
    case 13:                               // CHECK: the same, and the corner must be the one the motor test named
      tilt_tick(now);
      break;
    case 14:                               // START: each motor three times at idle, by itself
      if (sp_on || now - sp_end < 800) return;
      if (m_k >= 4) { phase(16, now); return; }
      {
        // the quad was just in someone's hands, tipped: wait until it stands level and still on the table
        float r = 0, p = 0, sd = 0;
        int n = 0;
        if (!att_window(now, 1000, &r, &p, &sd, &n) || n < 3 || fabsf(r) > 10.0f || fabsf(p) > 10.0f || sd > 1.0f) {
          say("Put the quad back on the table, standing level, and let go: then each motor starts three times by itself.");
          m_level_ms = 0;
          return;
        }
        if (!m_level_ms) { m_level_ms = now; say("Standing level: hands off, the motors start in a moment."); }
        if (now - m_level_ms < 1500) return;
        say("The %s motor starts at idle by itself, start %d of 3.", CORNER[m_k], m_rep + 1);
        float idle = floorf(m_arm * 100.0f + 0.5f);
        if (idle < 4) idle = 4;
        const char *why = spin(m_k + 1, idle, 1.2f, now);
        if (why) { warn("%s", why); phase(11, now); return; }
        phase(15, now);
      }
      break;
    case 15:
      if (sp_on) return;
      if (err[0]) { phase(11, now); return; }
      {
        int o = output_of_corner(m_k);
        m_tried[m_k]++;
        if (o >= 0 && sp_peak[o] > TURNING_RPM) m_started[m_k]++;
        if (++m_rep >= 3) { m_rep = 0; m_k++; }
      }
      phase(14, now);
      break;
    case 16: {                             // the verdict
      char d[110];
      float med = median4(m_chk_rpm);
      int slow = -1, worse = -1, unstarted = -1;
      for (int k = 0; k < 4; k++) {
        if (m_started[k] < m_tried[k] && unstarted < 0) unstarted = k;
        if (med > 0 && m_chk_rpm[k] < 0.6f * med && slow < 0) slow = k;
        if (med > 0 && m_chk_rpm[k] < 0.8f * med && worse < 0) worse = k;
      }
      uint16_t lo = 65535, hi = 0;
      for (int k = 0; k < 4; k++) { if (m_chk_rpm[k] < lo) lo = m_chk_rpm[k]; if (m_chk_rpm[k] > hi) hi = m_chk_rpm[k]; }
      if (m_no_telem || med <= 0) {
        snprintf(d, sizeof(d), "order and directions right, but the ESC reports no motor speed: take-off would be blocked");
        finish(R_FAIL, d, now);
      } else if (unstarted >= 0) {
        snprintf(d, sizeof(d), "the %s motor started only %d of %d times at idle: check its three solder joints",
                 CORNER[unstarted], m_started[unstarted], m_tried[unstarted]);
        finish(R_FAIL, d, now);
      } else if (slow >= 0) {
        snprintf(d, sizeof(d), "the %s motor turns slowly (%d rpm, the others about %.0f): does it spin freely? its solder joints?",
                 CORNER[slow], m_chk_rpm[slow], med);
        finish(R_FAIL, d, now);
      } else {
        set_dirty(D_MOTORS, false);
        static const char *const AB[4] = {"FR", "RR", "RL", "FL"};
        char rev[24] = "";
        size_t ro = 0;
        for (int o = 0; o < 4; o++)
          if (m_rv & (1u << o)) ro += (size_t)snprintf(rev + ro, sizeof(rev) - ro, "%s%d", ro ? ", " : "", o + 1);
        int at[4];
        for (int o = 0; o < 4; o++) at[o] = (m_fn[o] == 33) ? 0 : (m_fn[o] == 36 ? 1 : (m_fn[o] == 34 ? 2 : 3));
        snprintf(d, sizeof(d), "outputs 1-4 drive %s %s %s %s; turned round by the ESC: %s; %u-%u rpm at %.0f %%; each started 3 of 3%s",
                 AB[at[0]], AB[at[1]], AB[at[2]], AB[at[3]], ro ? rev : "none", lo, hi, m_pct, worse >= 0 ? "; one a little slow" : "");
        finish(worse >= 0 ? R_WARN : R_PASS, d, now);
      }
      break;
    }
    default:
      break;
  }
}

// ---------------------------------------------------------------- 9 pre-arm checks
// The checks before every take-off, with the propellers still off, standing where it will take off:
// each motor started at idle on its own, in ArduPilot's test order, and its speed read back from the
// ESC; the battery's charge; then GUIDED, the mode the companion flies in, and the flight controller's
// own pre-arm checks in it. The four results are kept apart for the page (f_it, f_itd).
void Setup::tick_finish(uint32_t now) {
  switch (ph) {
    case 0:                                // which output drives which corner; then waiting for "propellers off" and "go"
      if (!f_read && jn && job_done()) {
        float v = 0;
        bool all = true;                   // (without them a spinning motor could not be told from another output)
        for (int o = 0; o < 4; o++) {
          if (job_got(SERVO_FN[o], &v)) m_newfn[o] = (uint8_t)v;
          else all = false;
        }
        if (job_got("MOT_SPIN_ARM", &v)) m_arm = v;
        job_clear(false);
        if (!all) {
          finish(R_FAIL, "the flight controller did not give its motor settings: start the checks again", now);
          return;
        }
        f_read = true;
      }
      if (!f_read) say("Reading the motor settings...");
      else if (!m_props) say("Propellers off, battery in, the quad standing level on the floor where it will take off. Then tick the box.");
      else say("Ready: press Run the checks. Each motor starts by itself, one after another.");
      break;
    case 1: {                              // its own checks of its sensors take about half a minute after it starts
      if (fc_boot && fc_boot < 30000) {
        say("The flight controller started %u s ago. Its own checks take about half a minute: waiting...", (unsigned)(fc_boot / 1000));
        break;
      }
      float v = pilot->fc.volt;            // the battery, standing: volts a cell
      f_volt = v;
      f_cells = v > V_SPLIT ? 3 : 2;
      float pc = v / (float)f_cells;
      f_it[1] = pc >= CELL_OK ? R_PASS : (pc >= CELL_MIN ? R_WARN : R_FAIL);
      snprintf(f_itd[1], sizeof(f_itd[1]), "%.2f V, %.2f V a cell (%dS)%s", v, pc, f_cells,
               f_it[1] == R_PASS ? "" : (f_it[1] == R_WARN ? ": enough for a short hover only" : ": charge it, or swap it, first"));
      f_k = 0;
      f_level_ms = 0;
      phase(2, now);
      break;
    }
    case 2:                                // the next motor, once the quad stands level and still
      if (sp_on || now - sp_end < 800) return;
      if (f_k >= 4) { phase(4, now); return; }
      {
        float r = 0, p = 0, sd = 0;
        int n = 0;
        if (!att_window(now, 1000, &r, &p, &sd, &n) || n < 3 || fabsf(r) > 10.0f || fabsf(p) > 10.0f || sd > 1.0f) {
          say("Stand the quad level on the floor and take your hands off: then each motor starts by itself.");
          f_level_ms = 0;
          return;
        }
        if (!f_level_ms) {
          f_level_ms = now;
          say("Standing level: hands off, the motors start in a moment.");
        }
        if (now - f_level_ms < 1500) return;
        float idle = floorf(m_arm * 100.0f + 0.5f);
        if (idle < 4) idle = 4;
        say("Motor %d of 4, the %s one, at idle by itself.", f_k + 1, CORNER[f_k]);
        const char *why = spin(f_k + 1, idle, 1.5f, now);
        if (why) {                         // (propellers no longer confirmed, the battery out, not level): back to waiting
          warn("%s.", why);
          phase(0, now);
          return;
        }
        phase(3, now);
      }
      break;
    case 3:                                // spinning; then what the ESC said
      if (sp_on) return;
      if (err[0]) {                        // the flight controller refused the motor test, with its reason
        f_it[0] = R_FAIL;
        snprintf(f_itd[0], sizeof(f_itd[0]), "the %s motor did not start: %s", CORNER[f_k], err);
        finish_checks(now);
        return;
      }
      {
        int o = output_of_corner(f_k);
        uint16_t other = 0;
        for (int i = 0; i < 4; i++)
          if (i != o && sp_peak[i] > other) other = sp_peak[i];
        f_rpm[f_k] = (o >= 0 && sp_cnt[o]) ? (uint16_t)(sp_sum[o] / sp_cnt[o]) : 0;
        f_peak[f_k] = o >= 0 ? sp_peak[o] : 0;
        f_other[f_k] = other;
        f_spun[f_k] = 1;
        f_k++;
      }
      phase(2, now);
      break;
    case 4: {                              // the four motors' verdict; then GUIDED
      if (now - sp_end < 1500 || pilot->fc.armed) return;   // (still armed a while after a spin: spin_tick raises the alarm)
      bool back = false;
      f_it[0] = motors_verdict(f_rpm, f_peak, f_other, f_itd[0], (int)sizeof(f_itd[0]), &back);
      if (back) f_back = SU_MOTORS;
      f_mode_ms = 0;
      phase(5, now);
      break;
    }
    case 5:                                // GUIDED, the mode the companion flies in, so that its checks are the take-off's
      if (pilot->fc.mode == mav::MODE_GUIDED || now - ph_ms > 4000) {
        f_guided = pilot->fc.mode == mav::MODE_GUIDED;
        text_mark = text_n;
        cmd(mav::CMD_RUN_PREARM_CHECKS, 0, 0, 0, 0, 0, 0, 0, 2, 1500);
        phase(6, now);
        break;
      }
      if (!f_mode_ms || now - f_mode_ms >= 1000) {
        mav::Msg m;
        mav::make_set_mode(&m, pilot->fc.sysid, mav::MODE_GUIDED);
        send(m);
        f_mode_ms = now;
      }
      say("Asking the flight controller for its own checks...");
      break;
    case 6:                                // its checks: any complaint comes as a "PreArm:" message
      if (c_active || now - ph_ms < 3500) return;
      n_pre = texts_since(text_mark, "PreArm", pre, 6);
      if (c_res != mav::RESULT_ACCEPTED) {
        f_it[2] = R_FAIL;
        snprintf(f_itd[2], sizeof(f_itd[2]), "the flight controller did not run its checks");
      } else if (n_pre) {
        f_it[2] = R_FAIL;
        snprintf(f_itd[2], sizeof(f_itd[2]), "%s%s", pre[0], n_pre > 1 ? " (and more)" : "");
        if (f_back == SU_NONE && f_it[0] != R_FAIL)   // (a motor that failed is the cause to put right first)
          for (int i = 0; i < n_pre; i++) {
            uint8_t b = step_for_complaint(pre[i]);
            if (b != SU_NONE && (f_back == SU_NONE || b < f_back)) f_back = b;
          }
      } else {
        f_it[2] = R_PASS;
        snprintf(f_itd[2], sizeof(f_itd[2]), "no complaints");
      }
      f_it[3] = f_guided ? R_PASS : R_FAIL;
      snprintf(f_itd[3], sizeof(f_itd[3]), "%s", f_guided ? "it takes GUIDED standing here: it knows where it is"
                                                           : "it refused GUIDED standing here: no position estimate?");
      finish_checks(now);
      break;
    default:
      break;
  }
}

// The step's result from its four checks. A failure traced to an earlier step sends the set-up back
// there: that step, and every one after it, is done again (the result of this one stays, to say why).
void Setup::finish_checks(uint32_t now) {
  uint8_t worst = R_PASS;
  int first_bad = -1;
  for (int i = 0; i < 4; i++) {
    if (f_it[i] == R_FAIL) {
      worst = R_FAIL;
      if (first_bad < 0) first_bad = i;
    } else if (f_it[i] == R_WARN && worst != R_FAIL) {
      worst = R_WARN;
    }
  }
  if (worst == R_FAIL && first_bad < 0) first_bad = 0;
  char d[110];
  if (worst == R_FAIL) {
    snprintf(d, sizeof(d), "%s", f_itd[first_bad][0] ? f_itd[first_bad] : "a check was not done");
  } else {
    uint16_t lo = 65535, hi = 0;
    for (int k = 0; k < 4; k++) {
      if (f_rpm[k] < lo) lo = f_rpm[k];
      if (f_rpm[k] > hi) hi = f_rpm[k];
    }
    snprintf(d, sizeof(d), "motors %u-%u rpm, %.2f V a cell, no complaints%s%s", lo, hi, f_cells ? f_volt / (float)f_cells : 0.0f,
             f_it[0] == R_WARN ? "; one motor a little slow" : "", f_it[1] == R_WARN ? "; battery: a short hover only" : "");
  }
  uint8_t back = worst == R_FAIL ? f_back : (uint8_t)SU_NONE;
  finish(worst, d, now);
  if (back != SU_NONE) {
    // a motor on another output than its corner's: the flight controller would arm and flip, so the
    // companion refuses a take-off until step 8 has proven the motors again (the other causes, a missing
    // calibration or a pack the script refuses, the flight controller refuses to arm with by itself)
    if (back == SU_MOTORS) set_dirty(D_MOTORS, true);
    invalidate_from(back);
  }
}

// ---------------------------------------------------------------- the page's requests
int Setup::command(const char *q, uint32_t now, char *out, int max) {
  if (now == 0) now = 1;
  char a[12] = "";
  double v = 0;
  if (num(q, "t", &v) && v > 1e12) epoch_off = (int64_t)v - (int64_t)now;   // the phone's clock, for the record
  page_ms = now;
  const char *why = 0;
  static char whybuf[160];
  if (!arg(q, "a", a, sizeof(a))) {
    why = "no command";
  } else if (!strcmp(a, "start")) {
    int s = num(q, "s", &v) ? (int)v : -1;
    if (cur != SU_NONE && cur != s) why = "another step is under way: finish it or stop it first";
    else if (sw_ph) why = "the flight controller is being told about its sensor: wait a moment";
    else if (s < 0 || s >= SU_COUNT) why = "no such step";
    else if ((why = cannot_start((uint8_t)s, now)) == 0) {
      if (cur == s) cancel(now, "started again");
      if (cur == SU_NONE) begin((uint8_t)s, now);
      else why = "the step is ending: try again in a moment";
    }
  } else if (!strcmp(a, "cancel")) {
    cancel(now, "stopped from the page");
  } else if (!strcmp(a, "stop")) {         // motors: stop at once (in any step)
    stop_motors();
    if (cur == SU_MOTORS && (ph == 4 || ph == 12)) phase(ph - 1, now);
    if (cur == SU_MOTORS && (ph == 14 || ph == 15)) phase(11, now);
    if (cur == SU_FINISH && ph >= 1 && ph <= 4) {
      warn("Motors stopped. Press Run the checks to start them again.");
      phase(0, now);
    }
  } else if (!strcmp(a, "sensor")) {       // the sensor switch: on=1 a sensor is fitted, on=0 none is
    if (!num(q, "on", &v) || (v != 0 && v != 1)) why = "say on=1 (fitted) or on=0 (none)";
    else why = sensor_switch(v == 1, now);
  } else if (cur == SU_NONE) {
    why = "no step is under way";
  } else if (!strcmp(a, "write")) {        // settings: one card (the person's answer to it), or all that is left (c=-1)
    int c = num(q, "c", &v) ? (int)v : -2;
    int first = 0;                         // the cards go in order too: the first one not yet confirmed is next
    while (first < GOLDEN_CARDS && ((set_done >> first) & 1)) first++;
    if (cur != SU_SETTINGS || ph != 1) why = "not now";
    else if (c < -1 || c >= GOLDEN_CARDS) why = "no such card";
    else if (c >= 0 && c != first && !((set_done >> c) & 1)) {
      snprintf(whybuf, sizeof(whybuf), "the decisions go in order: number %d is next", first + 1);
      why = whybuf;
    } else {
      write_card(c, now);
      if (jn) phase(2, now);
      else if (c >= 0) set_done = (uint8_t)(set_done | (1u << c));   // nothing differed: the board confirms it as it is
    }
  } else if (!strcmp(a, "apply")) {        // settings: write what is left, restart, write what appeared, restart, check
    if (cur != SU_SETTINGS || ph != 1) why = "not now";
    else if ((set_done & ((1u << GOLDEN_CARDS) - 1)) != ((1u << GOLDEN_CARDS) - 1)) why = "answer every card first";
    else {
      write_card(-1, now);
      if (jn) { set_apply = true; phase(2, now); }
      else if (set_wrote || count_card(-1, I_MISSING)) { reboot_start(now); phase(3, now); }
      else verify_done(now);
    }
  } else if (!strcmp(a, "go")) {           // the person is ready for what the page asked
    if (cur == SU_TILT && ph == 0) { t_tries = 0; phase(1, now); }
    else if (cur == SU_LEVEL && (ph == 1 || ph == 5)) { l_accepted = false; l_still = 0; phase(2, now); }
    else if (cur == SU_LEVEL && ph == 3) { l_still = 0; phase(4, now); }
    else if (cur == SU_SENSORS && (ph == 0 || ph == 2)) {
      int nx = -1;                         // the parts go in order: the first not passed (one that failed is done again first)
      for (int k = 0; k < 3; k++)
        if (s_ok[k] != R_PASS) { nx = k; break; }
      if (nx < 0) why = "all three are done";
      else s_sub = nx;
      if (!why) {
        s_ok[s_sub] = 0;
        s_high = s_low = false;
        s_top = 0;
        s_fit = FlowFit();
        phase(1, now);
      }
    } else if (cur == SU_BATTERY && ph == 3) {
      char d[110];
      uint8_t r = b_ok ? R_PASS : R_FAIL;
      if (b_ok && b_meter > 0) {           // a meter's reading, compared (nothing is changed): far out, an instructor looks
        float e = 100.0f * (pilot->fc.volt - b_meter) / b_meter;
        if (fabsf(e) > 5.0f) r = R_WARN;
        snprintf(d, sizeof(d), "%s; meter %.2f V (%+.1f %%)%s", b_detail, b_meter, e, fabsf(e) > 5.0f ? ": tell an instructor" : "");
      } else {
        snprintf(d, sizeof(d), "%s", b_detail);
      }
      finish(r, d, now);
    } else if (cur == SU_FINISH && ph == 0) {
      if (!f_read) why = "still reading the motor settings: a moment";
      else if (!m_props || now - m_props > 600000) why = "first confirm that all four propellers are off";
      else if (pilot->fc.volt < 5.0f) why = "plug in the battery first: the motors cannot turn without it";
      else {
        for (int i = 0; i < 4; i++) {
          f_rpm[i] = f_peak[i] = f_other[i] = 0;
          f_spun[i] = 0;
          f_it[i] = R_NONE;
          f_itd[i][0] = 0;
        }
        f_back = SU_NONE;
        f_guided = false;
        f_mode_ms = 0;
        msg[0] = err[0] = 0;
        phase(1, now);
      }
    } else why = "not now";
  } else if (!strcmp(a, "redo")) {         // sensors: one part (n = 0 height, 1 flow, 2 floor) not passed yet
    // (the page offers only the next part, in order; a part that has passed is not done again)
    int k = num(q, "n", &v) ? (int)v : -1;
    if (cur != SU_SENSORS || (ph != 0 && ph != 2) || k < 0 || k > 2) why = "not now";
    else if (s_ok[k] == R_PASS) why = "that part has passed already";
    else {
      s_sub = k;
      s_ok[k] = 0;
      s_high = s_low = false;
      s_top = 0;
      s_fit = FlowFit();
      phase(1, now);
    }
  } else if (!strcmp(a, "take")) {         // accelerometer: this position
    if (cur != SU_ACCEL || ph != 3 || a_pos < 1 || a_pos > 6) why = "not now";
    else {
      float mean[3], spread = 0, gyro = 0;
      int n = 0, axis = 0, sign = 0;
      float share = 0;
      if (!imu_window(now, 1200, mean, &spread, &gyro, &n) || n < 8) why = "no accelerometer readings yet: wait a moment";
      else {
        pose_of(mean[0], mean[1], mean[2], &axis, &sign, &share);
        if (axis != ACAL_AXIS[a_pos] || sign != ACAL_SIGN[a_pos] || share < 0.80f) {
          snprintf(whybuf, sizeof(whybuf), "not taken: the quad is %s, and it must be %s", share < 0.8f ? "tilted" : pose_name(axis, sign),
                   ACAL_NAME[a_pos]);
          why = whybuf;
        } else if (gyro > 4.0f || spread > 0.08f) {
          why = "not taken: it is moving. Rest it against the table and let go, or hold it rock steady";
        } else {                           // (hands-on only: nothing is sent to the board)
          a_taken = (uint8_t)(a_taken | (1u << a_pos));
          a_sent = now;
          msg[0] = 0;
          phase(4, now);
        }
      }
    }
  } else if (!strcmp(a, "accept")) {       // level: carry on with a board somewhat off square
    if (cur != SU_LEVEL || ph != 5) why = "not now";
    else { l_accepted = true; phase(6, now); }
  } else if (!strcmp(a, "meter")) {        // battery: what the meter reads
    if (cur != SU_BATTERY || ph != 3 || !num(q, "v", &v) || v < 3 || v > 30) why = "a voltage between 3 and 30, please";
    else {
      b_meter = (float)v;
      float e = 100.0f * (pilot->fc.volt - b_meter) / b_meter;
      if (fabsf(e) <= 2.0f) say("The board reads %.2f V, your meter %.2f V: %+.1f %%, close enough.", pilot->fc.volt, b_meter, e);
      else if (fabsf(e) <= 5.0f) say("The board reads %.2f V, your meter %.2f V: %+.1f %%. Near enough to fly.", pilot->fc.volt, b_meter, e);
      else warn("The board reads %.2f V, your meter %.2f V: %+.1f %%. Tell an instructor.", pilot->fc.volt, b_meter, e);
    }
  } else if (!strcmp(a, "props")) {        // motors, pre-arm: the propellers are off (ok=1), or the confirmation is taken back
    if (cur != SU_MOTORS && cur != SU_FINISH) why = "not now";
    else m_props = (num(q, "ok", &v) && v == 1) ? now : 0;
    if (!m_props) stop_motors();
  } else if (!strcmp(a, "faster")) {       // motors: a little faster, to see the direction better
    if (cur != SU_MOTORS) why = "not now";
    else if (m_pct >= 12) why = "this is as fast as the motor test goes here";
    else m_pct = m_pct + 4 > 12 ? 12 : m_pct + 4;
  } else if (!strcmp(a, "spin")) {         // motors: turn the output or the motor that is next
    if (cur != SU_MOTORS || (ph != 3 && ph != 11)) why = "not now";
    else {
      text_mark = text_n;
      int test = ph == 3 ? motor_test_number(m_fn[m_o]) : m_k + 1;
      why = spin(test, m_pct, 2.0f, now);
      if (!why) phase(ph + 1, now);
    }
  } else if (!strcmp(a, "answer")) {       // motors, FIND: d = cw|ccw|unsure (the corner is the one tipped down); c=none: nothing turned
    char c[8] = "", d[8] = "";
    arg(q, "c", c, sizeof(c));
    arg(q, "d", d, sizeof(d));
    bool nothing = !strcmp(c, "none");
    if (cur != SU_MOTORS || ph != 5) why = "not now";
    else if (!nothing && !strcmp(d, "unsure")) {
      warn("Spin it again and watch the motor's bell from above. A piece of tape on it makes the direction easy to see; Faster helps too.");
      phase(3, now);
    } else if (!nothing && m_tc < 0) why = "first tip the quad toward the motor that turned: the quad itself tells which one it is";
    else {
      // The corner is the flight controller's own reading of the tip, not anything the page says:
      // on 9 December a person who saw the quad from its camera end named every motor's diagonal
      // opposite on a drawing with the camera at the top, the order was written so, and it flipped.
      int corner = nothing ? -1 : m_tc;
      int turned = -1, others = 0;
      for (int o = 0; o < 4; o++)
        if (m_peak_last[o] > TURNING_RPM) {
          if (o == m_o) turned = o;
          else others++;
        }
      bool any = turned >= 0 || others > 0;
      if (corner < 0) {                    // "none"
        if (turned >= 0) snprintf(whybuf, sizeof(whybuf), "The ESC says output %d did turn (%u rpm). Watch again: a piece of tape on the motor's bell helps.", m_o + 1, m_peak_last[m_o]);
        else snprintf(whybuf, sizeof(whybuf), "Output %d did not turn. Check that motor's three solder joints and that the battery is in, then spin it again.", m_o + 1);
        warn("%s", whybuf);
        phase(3, now);
      } else if (strcmp(d, "cw") && strcmp(d, "ccw")) {
        why = "say which way it turned: clockwise or anticlockwise, seen from above";
      } else if (others > 0 && turned < 0) {
        snprintf(whybuf, sizeof(whybuf), "The ESC says another output turned, not output %d: the settings are not what this page read. Start this step again.", m_o + 1);
        why = whybuf;
        finish(R_FAIL, "the motor test turned another output than the one asked for", now);
      } else {
        if (!any) m_no_telem = true;       // the person saw it turn, the ESC said nothing: no motor speed to take off with
        m_corner[m_o] = (uint8_t)corner;
        m_cw[m_o] = !strcmp(d, "cw") ? 1 : 0;
        m_have[m_o] = true;
        msg[0] = 0;
        if (++m_o >= 4) phase(6, now);
        else phase(3, now);
      }
    }
  } else if (!strcmp(a, "check")) {        // motors, CHECK: d = cw|ccw|unsure; the corner is the one tipped down
    char d[8] = "";
    arg(q, "d", d, sizeof(d));
    if (cur != SU_MOTORS || ph != 13) why = "not now";
    else if (strcmp(d, "cw") && strcmp(d, "ccw")) {
      warn("Spin it again and watch the motor's bell from above.");
      phase(11, now);
    } else if (m_tc < 0) {
      why = "first tip the quad toward the motor that turned: the quad itself tells which one it is";
    } else {
      int o = output_of_corner(m_k);
      bool any = false;
      for (int i = 0; i < 4; i++) any = any || m_peak_last[i] > TURNING_RPM;
      bool cw = !strcmp(d, "cw");
      bool must_cw = (CORNER_CW[m_k] != 0) != m_out;
      if (m_tc != m_k || cw != must_cw) {
        if (m_tc != m_k)
          snprintf(whybuf, sizeof(whybuf), "That was the %s motor, and the %s one should have turned: the order is not right yet. Let's find each output again.",
                   CORNER[m_tc], CORNER[m_k]);
        else
          snprintf(whybuf, sizeof(whybuf), "The %s motor turned %s, and it must turn %s. Let's find each output again.", CORNER[m_k],
                   cw ? "clockwise" : "anticlockwise", must_cw ? "clockwise" : "anticlockwise");
        warn("%s", whybuf);
        m_o = 0;
        for (int i = 0; i < 4; i++) m_have[i] = false;
        phase(3, now);
      } else if (any && (o < 0 || m_peak_last[o] <= TURNING_RPM)) {
        snprintf(whybuf, sizeof(whybuf), "The ESC says a different output turned than the one set for the %s corner. Let's find each output again.", CORNER[m_k]);
        warn("%s", whybuf);
        m_o = 0;
        for (int i = 0; i < 4; i++) m_have[i] = false;
        phase(3, now);
      } else {
        if (!any) m_no_telem = true;
        msg[0] = 0;
        if (++m_k >= 4) {
          m_k = 0;
          m_rep = 0;
          for (int i = 0; i < 4; i++) { m_started[i] = 0; m_tried[i] = 0; }
          say("All four right. Last: put it back on the table, and each motor starts three times at idle, to see that it starts every time.");
          m_level_ms = 0;
          phase(14, now);
        } else {
          phase(11, now);
        }
      }
    }
  } else {
    why = "unknown command";
  }
  Out w(out, max);
  if (why) {
    w.f("{\"ok\":0,\"why\":");
    w.s(why);
    w.f("}");
  } else {
    w.f("{\"ok\":1}");
  }
  return w.done();
}

// ---------------------------------------------------------------- the page's view
int Setup::json(char *out, int max, uint32_t now, int card) {
  page_ms = now ? now : 1;
  const Telemetry &f = pilot->fc;
  Out w(out, max);
  bool l = link(now);
  // the sensor switch: whether the flight controller is set up without a flow sensor (0, 1; -1 not known yet),
  // whether the switch is at work, how its last use ended, and in what words
  w.f("{\"sen\":{\"bare\":%d,\"ph\":%d,\"res\":%d,\"msg\":", !f.sensors_known ? -1 : (pilot->no_sensor(now) ? 1 : 0), sw_ph, sw_res);
  w.s(sw_msg);
  w.f("},\"link\":%d,\"armed\":%d,\"volt\":%.2f,\"state\":", l ? 1 : 0, f.armed ? 1 : 0, f.volt);
  w.s(pilot->state_name());
  w.f(",\"fc\":{\"fw\":");
  w.s(fw);
  w.f(",\"board\":");
  w.s(board);
  w.f(",\"uid\":");
  w.s(uid);
  w.f(",\"frame\":");
  w.s(frame);
  w.f(",\"id\":%d,\"tries\":%d,\"gate\":%d},\"want\":{\"fw\":", ident ? 1 : 0, ident_tries, gate_ok() ? 1 : (ident && ident_done ? 2 : 0));
  w.s(want_firmware);
  w.f(",\"board\":");
  w.s(want_board ? want_board : "");
  w.f(",\"src\":");
  w.s(GOLDEN_SOURCE);
  w.f(",\"sha\":");
  w.s(GOLDEN_SHA);
  w.f(",\"n\":%d},\"wire\":{\"bytes\":%lu,\"frames\":%lu,\"ubx\":%ld},", GOLDEN_N, (unsigned long)pilot->raw_bytes,
      (unsigned long)pilot->good_frames(), pilot->ubx_ms ? (long)(now - pilot->ubx_ms) : -1L);
  w.f("\"cur\":%d,\"last\":%d,\"next\":%d,\"ph\":%d,\"phage\":%lu,\"hold\":%d,\"dirty\":%d,\"msg\":", cur == SU_NONE ? -1 : cur,
      last == SU_NONE ? -1 : last, next_step(), ph, (unsigned long)(now - ph_ms), hold_pilot() ? 1 : 0, dirty);
  w.s(msg);
  w.f(",\"warn\":%d,\"err\":", msg_warn ? 1 : 0);
  w.s(err);
  w.f(",\"res\":[");
  for (int i = 0; i < SU_COUNT; i++) {
    w.f("%s[%d,%lu,", i ? "," : "", res[i].r, (unsigned long)res[i].when);
    w.s(res[i].detail);
    w.f("]");
  }
  w.f("],\"texts\":[");
  {
    int k = 0;
    for (uint32_t i = text_n; i > 0 && k < 8; i--, k++) {
      if (text_n - i >= (uint32_t)TEXTS) break;
      const Text &t = texts[(i - 1) % TEXTS];
      w.f("%s[%d,%lu,", k ? "," : "", t.sev, (unsigned long)(now - t.ms));
      w.s(t.t);
      w.f("]");
    }
  }
  w.f("],\"set\":{\"cards\":[");
  for (int c = 0; c < GOLDEN_CARDS; c++)
    w.f("%s[%d,%d,%d,%d,%d]", c ? "," : "", count_card(c, -1), count_card(c, I_SAME), count_card(c, I_DIFF) + count_card(c, I_WFAIL),
        count_card(c, I_MISSING), count_card(c, I_WROTE));
  w.f("],\"cells\":%d,\"done\":%d,\"job\":[%d,%d],\"card\":%d,\"items\":[", batt_cells_seen, set_done, jn - jfly - (jn - jnext), jn,
      card >= 0 ? card : set_card);
  // card >= 0: that card's lines; -2: every line not as tested; -1: the card being written, if any
  int show = card >= 0 ? card : (card == -2 ? -1 : (cur == SU_SETTINGS ? set_card : -3));
  int more = 0;
  if (show >= -1) {
    int k = 0;
    for (int i = 0; i < GOLDEN_N; i++) {
      if (show >= 0 && GOLDEN[i].card != show) continue;
      if (show < 0 && ist[i] == I_SAME) continue;     // all cards: only what is not right
      if (k >= 40) { more++; continue; }               // (the view stays small enough for the XIAO's buffer)
      w.f("%s[", k++ ? "," : "");
      w.s(GOLDEN[i].name);
      // a quad built props out, or set up without the flow sensor: its own values are what the card shows
      // (not so a learned hover thrust or the battery script's levels: there the tested value stays shown)
      float shown = GOLDEN[i].value;
      if (ist[i] == I_SAME && !same_value(igot[i], GOLDEN[i].value) && !(GOLDEN[i].flags & (GF_LEARNED | GF_BATTERY))) shown = igot[i];
      w.f(",%.7g,%.7g,%d]", (double)shown, (double)igot[i], ist[i]);
    }
  }
  w.f("],\"more\":%d}", more);
  uint8_t s = cur != SU_NONE ? cur : last;
  if (s == SU_TILT) {
    float r = 0, p = 0, sd = 0;
    int n = 0;
    att_window(now, 600, &r, &p, &sd, &n);
    w.f(",\"tilt\":{\"r\":%.1f,\"p\":%.1f,\"dr\":%.1f,\"dp\":%.1f,\"nose\":[%.1f,%.1f],\"right\":[%.1f,%.1f],\"base\":[%.1f,%.1f],\"tries\":%d}",
        r, p, t_dr, t_dp, t_nose[0], t_nose[1], t_right[0], t_right[1], tb_r, tb_p, t_tries);
  } else if (s == SU_ACCEL) {
    float mean[3] = {0, 0, 0}, spread = 0, gyro = 0, share = 0;
    int n = 0, axis = -1, sign = 0;
    if (imu_window(now, 1200, mean, &spread, &gyro, &n) && n >= 8) pose_of(mean[0], mean[1], mean[2], &axis, &sign, &share);
    bool match = a_pos >= 1 && a_pos <= 6 && axis == ACAL_AXIS[a_pos] && sign == ACAL_SIGN[a_pos] && share >= 0.8f;
    bool still = n >= 8 && gyro <= 4.0f && spread <= 0.08f;
    w.f(",\"acal\":{\"pos\":%d,\"asked\":%d,\"taken\":%d,\"pose\":[%d,%d,%.2f,%.1f,%.3f,%d],\"match\":%d,\"still\":%d,\"is\":",
        a_pos, a_asked, a_taken, axis, sign, share, gyro, spread, n, match ? 1 : 0, still ? 1 : 0);
    w.s(n >= 8 ? (share >= 0.8f ? pose_name(axis, sign) : "tilted") : "");
    w.f(",\"before\":[%.3f,%.3f,%.3f,%.4f,%.4f,%.4f],\"after\":[%.3f,%.3f,%.3f,%.4f,%.4f,%.4f]}", a_before[0], a_before[1],
        a_before[2], a_before[3], a_before[4], a_before[5], a_after[0], a_after[1], a_after[2], a_after[3], a_after[4], a_after[5]);
  } else if (s == SU_LEVEL) {
    float r = 0, p = 0, sd = 0;
    int n = 0;
    att_window(now, 600, &r, &p, &sd, &n);
    w.f(",\"level\":{\"m1\":[%.2f,%.2f],\"m2\":[%.2f,%.2f],\"b\":[%.2f,%.2f],\"t\":[%.2f,%.2f],\"chk\":[%.2f,%.2f],\"att\":[%.1f,%.1f],"
        "\"trim0\":[%.2f,%.2f],\"turn\":%.0f}",
        l_m1[0], l_m1[1], l_m2[0], l_m2[1], l_b[0], l_b[1], l_t[0], l_t[1], l_check[0], l_check[1], p, r, l_trim0[0] * R2D,
        l_trim0[1] * R2D, l_turn);
  } else if (s == SU_SENSORS) {
    w.f(",\"sens\":{\"sub\":%d,\"ok\":[%d,%d,%d],\"why\":[", s_sub, s_ok[0], s_ok[1], s_ok[2]);
    for (int k = 0; k < 3; k++) {
      if (k) w.f(",");
      w.s(s_why[k]);
    }
    w.f("],\"rng\":%d,\"rmin\":%d,\"rmax\":%d,\"rage\":%ld,\"top\":%d,\"high\":%d,\"low\":%d,\"fq\":%d,\"fage\":%ld,"
        "\"flow\":[%d,%d,%.0f,%.2f,%.2f,%d],\"floor\":[%d,%d,%d,%d]}",
        rng_cm, rng_min, rng_max, rng_ms ? (long)(now - rng_ms) : -1L, s_top, s_high ? 1 : 0, s_low ? 1 : 0, flow_q,
        flow_ms ? (long)(now - flow_ms) : -1L, s_fit.roll_n, s_fit.pitch_n, s_fit.angle_deg(), s_fit.agree(), s_fit.scale(), s_fit.n,
        f_rn, f_rgood, f_en, f_epos);
  } else if (s == SU_BATTERY) {
    w.f(",\"batt\":{\"lev\":[%.2f,%.2f,%.2f,%.2f],\"cells\":%d,\"want\":%d,\"mult\":%.3f,\"meter\":%.2f,\"ok\":%d,\"pre\":[", b_lev[0],
        b_lev[1], b_lev[2], b_lev[3], b_cells, b_want, b_mult, b_meter, b_ok ? 1 : 0);
    for (int i = 0; i < n_pre; i++) {
      if (i) w.f(",");
      w.s(pre[i]);
    }
    w.f("]}");
  } else if (s == SU_MOTORS) {
    uint16_t now_rpm[4] = {0, 0, 0, 0};
    if (esc_ms && now - esc_ms < 600)
      for (int i = 0; i < 4; i++) now_rpm[i] = esc_rpm[i];
    w.f(",\"mot\":{\"fn\":[%d,%d,%d,%d],\"rv\":%lu,\"pct\":%.0f,\"props\":%d,\"o\":%d,\"k\":%d,\"spin\":%d,\"rpm\":[%u,%u,%u,%u],"
        "\"peak\":[%u,%u,%u,%u],\"have\":[%d,%d,%d,%d],\"corner\":[%d,%d,%d,%d],\"cw\":[%d,%d,%d,%d],\"newfn\":[%d,%d,%d,%d],"
        "\"newrv\":%lu,\"chk\":[%u,%u,%u,%u],\"started\":[%d,%d,%d,%d],\"tried\":[%d,%d,%d,%d],\"telem\":%d,\"alarm\":%d,\"escage\":%ld,\"bd\":%.0f,"
        "\"tip\":[%.1f,%.1f,%d,%d],\"settle\":%d,\"out\":%d}",
        m_fn[0], m_fn[1], m_fn[2], m_fn[3], (unsigned long)m_rv, m_pct, m_props ? 1 : 0, m_o, m_k, sp_on ? 1 : 0, now_rpm[0],
        now_rpm[1], now_rpm[2], now_rpm[3], m_peak_last[0], m_peak_last[1], m_peak_last[2], m_peak_last[3], m_have[0] ? 1 : 0,
        m_have[1] ? 1 : 0, m_have[2] ? 1 : 0, m_have[3] ? 1 : 0, m_corner[0], m_corner[1], m_corner[2], m_corner[3], m_cw[0],
        m_cw[1], m_cw[2], m_cw[3], m_newfn_want[0], m_newfn_want[1], m_newfn_want[2], m_newfn_want[3],
        (unsigned long)m_newrv_want, m_chk_rpm[0], m_chk_rpm[1], m_chk_rpm[2], m_chk_rpm[3], m_started[0], m_started[1],
        m_started[2], m_started[3], m_tried[0], m_tried[1], m_tried[2], m_tried[3], m_no_telem ? 1 : 0, sp_alarm ? 1 : 0,
        esc_ms ? (long)(now - esc_ms) : -1L, m_bd, m_dr, m_dp, m_tc, m_tcand,
        (cur == SU_MOTORS && ph == 14 && (!m_level_ms || now - m_level_ms < 1500)) ? 1 : 0, m_out ? 1 : 0);
  } else if (s == SU_FINISH) {
    uint16_t now_rpm[4] = {0, 0, 0, 0};
    if (esc_ms && now - esc_ms < 600)
      for (int i = 0; i < 4; i++) now_rpm[i] = esc_rpm[i];
    w.f(",\"fin\":{\"guided\":%d,\"props\":%d,\"read\":%d,\"k\":%d,\"spin\":%d,\"settle\":%d,\"rpm\":[%u,%u,%u,%u],\"peak\":[%u,%u,%u,%u],"
        "\"other\":[%u,%u,%u,%u],\"spun\":[%d,%d,%d,%d],\"now\":[%u,%u,%u,%u],\"volt\":%.2f,\"cells\":%d,\"back\":%d,\"alarm\":%d,\"items\":[",
        pilot->fc.mode == mav::MODE_GUIDED ? 1 : 0, m_props ? 1 : 0, f_read ? 1 : 0, f_k, sp_on ? 1 : 0,
        (cur == SU_FINISH && ph == 2 && (!f_level_ms || now - f_level_ms < 1500)) ? 1 : 0, f_rpm[0], f_rpm[1], f_rpm[2], f_rpm[3],
        f_peak[0], f_peak[1], f_peak[2], f_peak[3], f_other[0], f_other[1], f_other[2], f_other[3], f_spun[0], f_spun[1], f_spun[2],
        f_spun[3], now_rpm[0], now_rpm[1], now_rpm[2], now_rpm[3], f_volt, f_cells, f_back == SU_NONE ? -1 : f_back, sp_alarm ? 1 : 0);
    for (int i = 0; i < 4; i++) {
      w.f("%s[%d,", i ? "," : "", f_it[i]);
      w.s(f_itd[i]);
      w.f("]");
    }
    w.f("],\"pre\":[");
    for (int i = 0; i < n_pre; i++) {
      if (i) w.f(",");
      w.s(pre[i]);
    }
    w.f("]}");
  }
  w.f("}");
  return w.done();
}

int Setup::summary_json(char *out, int max, uint32_t now) const {
  Out w(out, max);
  int st = 0;
  const char *why = "";
  bool known = link(now) && ident && ident_done;
  if (known) {
    st = 1;
    for (int i = 0; i < SU_COUNT && st == 1; i++)
      if (res[i].r != R_PASS && res[i].r != R_WARN) {
        st = 2;
        why = res[i].r == R_FAIL ? "a set-up step failed" : "set-up not finished";
      }
    if (dirty) { st = 2; why = "set-up not finished"; }
    if (!gate_ok()) { st = 2; why = "wrong flight controller software"; }
  }
  w.f("{\"st\":%d,\"busy\":%d,\"why\":", st, cur != SU_NONE ? 1 : 0);
  w.s(why);
  w.f("}");
  return w.done();
}

// ---------------------------------------------------------------- records
int Setup::record_text(char *out, int max) const {
  Out w(out, max);
  w.f("v=2\nu=%s\nd=%d\n", rec_uid, dirty);
  for (int i = 0; i < SU_COUNT; i++)
    if (res[i].r) w.f("r%d=%d,%lu,%s\n", i, res[i].r, (unsigned long)res[i].when, res[i].detail);
  return w.done();
}

void Setup::restore(const char *record, const char *backup, int backup_len) {
  bool v2 = false;
  if (record) {
    const char *s = record;
    while (*s) {
      const char *e = strchr(s, '\n');
      size_t len = e ? (size_t)(e - s) : strlen(s);
      char line[160];
      if (len >= sizeof(line)) len = sizeof(line) - 1;
      memcpy(line, s, len);
      line[len] = 0;
      if (!strncmp(line, "v=", 2)) {
        v2 = atoi(line + 2) >= 2;
      } else if (!strncmp(line, "u=", 2)) {
        strncpy(rec_uid, line + 2, sizeof(rec_uid) - 1);
        rec_uid[sizeof(rec_uid) - 1] = 0;
      } else if (!strncmp(line, "d=", 2)) {
        dirty = (uint8_t)atoi(line + 2);
      } else if (line[0] == 'r' && line[1] >= '0' && line[1] <= '8' && line[2] == '=') {
        int i = line[1] - '0', r = 0;
        unsigned long when = 0;
        int off = 0;
        if (sscanf(line + 3, "%d,%lu,%n", &r, &when, &off) >= 2 && off > 0 && r >= 0 && r <= 3) {
          res[i].r = (uint8_t)r;
          res[i].when = (uint32_t)when;
          strncpy(res[i].detail, line + 3 + off, sizeof(res[i].detail) - 1);
          res[i].detail[sizeof(res[i].detail) - 1] = 0;
        }
      }
      s = e ? e + 1 : s + len;
    }
  }
  // Before version 2 the motor step took the corner from a tap on a drawing, which can be every motor's
  // diagonal opposite (quad 1, 9 December): such a motor result, and the final check that leant on it,
  // do not count. The step is done again, by tipping.
  if (record && record[0] && !v2 && (res[SU_MOTORS].r || res[SU_FINISH].r)) {
    memset(&res[SU_MOTORS], 0, sizeof(res[SU_MOTORS]));
    memset(&res[SU_FINISH], 0, sizeof(res[SU_FINISH]));
    save_wanted = true;
  }
  keep_in_order();                         // a step passed out of order (before the order was kept) is done again, in order
  if (backup && backup_len > 0 && backup_len < (int)sizeof(bak)) {
    memcpy(bak, backup, (size_t)backup_len);
    bak[backup_len] = 0;
    bak_n = backup_len;
  }
}

int Setup::report_text(char *out, int max) const {
  static const char *const RN[4] = {"not done", "PASS", "FAIL", "PASS with a warning"};
  static const char *const TITLE[SU_COUNT] = {"Connect", "Tested settings", "Which way is up", "Accelerometer", "Level",
                                              "Sensors", "Battery", "Motors", "Pre-arm checks"};
  Out w(out, max);
  w.f("HF150 set-up report\n\nFlight controller: %s on %s, board %s\n", fw[0] ? fw : "(not read)", board[0] ? board : "?",
      uid[0] ? uid : "?");
  w.f("Tested settings in this companion: %s (sha %s), %d settings, for %s on %s\n", GOLDEN_SOURCE, GOLDEN_SHA, GOLDEN_N,
      want_firmware, want_board ? want_board : "any board");
  if (rec_uid[0] && strcmp(rec_uid, uid)) w.f("The results below belong to board %s.\n", rec_uid);
  w.f("\n");
  for (int i = 0; i < SU_COUNT; i++)
    w.f("%d. %-16s %s%s%s\n", i + 1, TITLE[i], RN[res[i].r & 3], res[i].detail[0] ? ": " : "", res[i].detail);
  if (dirty & D_SETTINGS) w.f("\nUNFINISHED: settings were written and not yet checked after a restart.\n");
  if (dirty & D_MOTORS) w.f("\nUNFINISHED: the motor order or directions were changed and not yet proven.\n");
  w.f("\nValues this page changed (as they were before), %d bytes:\n%s\n", bak_n, bak_n ? bak : "(none)\n");
  (void)STEP_KEY;
  return w.done();
}

}  // namespace hf

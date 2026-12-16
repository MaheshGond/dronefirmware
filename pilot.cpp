#include "pilot.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace hf {

// This companion's MAVLink identity: see COMPANION_SYSID in pilot.h.  The flight
// controller's GCS failsafe watches this heartbeat: if the companion stops
// talking, the flight controller lands by itself.
static const uint8_t MY_SYS = COMPANION_SYSID, MY_COMP = COMPANION_COMPID;

static const uint32_t LINK_TIMEOUT_MS = 2500;     // no heartbeat for this long: link is down
static const uint32_t PHONE_HOVER_MS = 1500;      // phone silent this long: stop moving
static const uint32_t PHONE_LAND_MS = 8000;       // phone silent this long: land
static const uint32_t JOG_HOLD_MS = 400;          // a jog request is good for this long
static const uint32_t TARGET_HOLD_MS = 600;       // a detection is good for this long
static const uint32_t SETPOINT_MS = 100;          // one velocity set point every 100 ms
static const uint32_t AI_HOLD_MS = 300;           // a participant's wish is good for this long
// Towards the end of the leash and towards either end of the height band the quad may only go
// so fast: this many m/s for each metre still to go, and nothing at the limit itself. (Until
// 1 December 2026 full speed was allowed right up to each limit. Against the real flight code,
// in ArduPilot's simulator, the quad then ran 8 cm past the leash and 15 cm below the lowest
// height before it stood: the flight controller needs half a second to follow a new command.)
static const float LIMIT_GAIN = 1.0f;
static const float LIMIT_NEAR = 0.05f;            // within this of a limit the phone is told "at the limit"
static const uint32_t BLIND_LAND_MS = 5000;       // in flight without height, or position and heading, for this long: land
static const uint32_t AI_PAUSE_MS = 1500;         // after the pilot's own hand: this long before it counts again
static const float FLOW_FALSE_RADS = 4.0f;        // a flow rate above this is not a real movement of a hovering quad
static const uint32_t FLOW_FALSE_HOLD_MS = 3000;  // ... and is remembered this long
static const uint32_t CLIMB_MS = 8000;            // a take-off that has not reached its height by now ends its climb step
static const float LIFTED_M = 0.2f;               // ... and if the quad is still lower than this, standing, it is called off

// ---- without position hold (a quad with no flow sensor set up): see pilot.h ----
// The quad is told a tilt, and a tilt is an acceleration, not a speed: held, it goes faster and
// faster, and let go, it coasts (ArduPilot's simulator, 12 December 2026: 5 degrees for one second
// gave 0.8 m/s, still 0.6 m/s three seconds later). So the pilot keeps a count of the speed the
// quad should have from the tilts it was given, with a guess at the air's drag; it tips the quad
// only until that count reaches what the sticks ask for, and tips it back when they are let go.
// It is a count, not a measurement: the quad still drifts, and only the person brings it back.
static const float NH_TILT_MAX = 0.0873f;         // 5 degrees: the most it is ever tipped
static const float NH_GAIN = 3.0f;                // m/s2 of tilt for each m/s the counted speed is off
static const float NH_DRAG_S = 3.0f;              // the counted speed dies away by itself over about this long
static const float NH_CLIMB_FULL = 0.5f;          // m/s at the ends of the thrust field (the golden WP_SPD_UP and WP_SPD_DN)
static const float NH_YAW_LEAD = 0.5f;            // rad: the heading asked for never runs further ahead of the quad than this
static const float GRAVITY = 9.81f;
static const float NH_TRIM_STEP = 0.004363f;      // a quarter of a degree a step
static const float NH_TRIM_MAX = 0.05236f;        // three degrees at most

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

const char *Pilot::mode_name(uint32_t mode) {
  switch (mode) {
    case mav::MODE_STABILIZE: return "STABILIZE";
    case 1: return "ACRO";
    case mav::MODE_ALT_HOLD: return "ALT_HOLD";
    case mav::MODE_AUTO: return "AUTO";
    case mav::MODE_GUIDED: return "GUIDED";
    case mav::MODE_LOITER: return "LOITER";
    case mav::MODE_RTL: return "RTL";
    case mav::MODE_LAND: return "LAND";
    case mav::MODE_POSHOLD: return "POSHOLD";
    case mav::MODE_BRAKE: return "BRAKE";
    case 20: return "GUIDED_NOGPS";
    case mav::MODE_FLOWHOLD: return "FLOWHOLD";
    default: return "OTHER";
  }
}

const char *Pilot::state_name() const {
  switch (st) {
    case State::NO_LINK: return "NO_LINK";
    case State::STANDBY: return "STANDBY";
    case State::STARTING: return "STARTING";
    case State::FLYING: return "FLYING";
    case State::LANDING: return "LANDING";
    case State::PILOT: return "PILOT";
  }
  return "?";
}

bool Pilot::link_ok(uint32_t now) const {
  return fc.seen && now - fc.last_heartbeat_ms <= LINK_TIMEOUT_MS;
}

int Pilot::cells() const {
  if (lim.cells) return lim.cells;
  if (fc.volt <= 0.5f) return 0;
  int n = (int)ceilf(fc.volt / 4.3f);
  return n < 1 ? 1 : (n > 6 ? 6 : n);
}

void Pilot::clamp_limits() {
  const Limits def;
  if (!isfinite(lim.max_alt)) lim.max_alt = def.max_alt;
  if (!isfinite(lim.min_alt)) lim.min_alt = def.min_alt;
  if (!isfinite(lim.takeoff_alt)) lim.takeoff_alt = def.takeoff_alt;
  if (!isfinite(lim.max_speed)) lim.max_speed = def.max_speed;
  if (!isfinite(lim.max_climb)) lim.max_climb = def.max_climb;
  if (!isfinite(lim.max_yaw_rate)) lim.max_yaw_rate = def.max_yaw_rate;
  if (!isfinite(lim.leash)) lim.leash = def.leash;
  lim.max_alt = clampf(lim.max_alt, 0.6f, caps.max_alt);
  lim.min_alt = clampf(lim.min_alt, 0.2f, 0.6f);
  lim.takeoff_alt = clampf(lim.takeoff_alt, 0.5f, lim.max_alt - 0.1f);
  lim.max_speed = clampf(lim.max_speed, 0.05f, caps.max_speed);
  lim.max_climb = clampf(lim.max_climb, 0.05f, caps.max_climb);
  lim.max_yaw_rate = clampf(lim.max_yaw_rate, 0.1f, caps.max_yaw_rate);
  lim.leash = clampf(lim.leash, 0.3f, caps.leash);
  lim.track_gain = clampf(lim.track_gain, 0.1f, 2.0f);
  lim.track_deadband = clampf(lim.track_deadband, 0.0f, 0.5f);
  lim.target_size = clampf(lim.target_size, 0.1f, 0.9f);
  lim.approach_speed = clampf(lim.approach_speed, 0.0f, lim.max_speed);
  if (lim.min_score > 100) lim.min_score = 100;
}

void Pilot::say(const char *s, uint32_t now) {
  if (note_keep_ms && now < note_keep_ms) return;       // a failure's reason is still being shown
  note_keep_ms = 0;
  strncpy(note, s, sizeof(note) - 1);
  note[sizeof(note) - 1] = 0;
  note_ms = now ? now : 1;
}

void Pilot::send(const mav::Msg &m) {
  if (txlen + 280 > (int)sizeof(txbuf)) return;      // full: drop it, the next one follows soon
  txlen += mav::pack(m, MY_SYS, MY_COMP, seq++, txbuf + txlen);
}

int Pilot::tx(uint8_t *out, int max) {
  int n = txlen < max ? txlen : max;
  if (n <= 0) return 0;
  memcpy(out, txbuf, (size_t)n);
  memmove(txbuf, txbuf + n, (size_t)(txlen - n));
  txlen -= n;
  return n;
}

void Pilot::rx(uint8_t c, uint32_t now) {
  mav::Msg m;
  raw_bytes++;
  if (prev_byte == 0xB5 && c == 0x62) ubx_ms = now ? now : 1;
  prev_byte = c;
  if (parser.feed(c, &m)) on_msg(m, now ? now : 1);
}

void Pilot::on_msg(const mav::Msg &m, uint32_t now) {
  if (m.id == mav::ID_HEARTBEAT) {
    // Only the flight controller's own heartbeat counts: an ArduPilot autopilot (3),
    // component 1.  Not a ground station's, not the flow sensor's, not ours echoed back.
    uint8_t type = m.u8(4), autopilot = m.u8(5);
    if (type == 6 || autopilot != 3 || m.compid != 1 || m.sysid == MY_SYS) return;
    // and while one flight controller is talking, no other system's heartbeat replaces it
    if (fc.seen && m.sysid != fc.sysid && now - fc.last_heartbeat_ms <= LINK_TIMEOUT_MS) return;
    fc.sysid = m.sysid;
    fc.compid = m.compid;
    fc.mode = m.u32(0);
    fc.armed = (m.u8(6) & mav::BASE_MODE_ARMED) != 0;
    fc.sys_status = m.u8(7);
    fc.last_heartbeat_ms = now;
    fc.last_any_ms = now;
    fc.seen = true;
    return;
  }
  if (!fc.seen || m.sysid != fc.sysid || m.compid != fc.compid) return;
  fc.last_any_ms = now;
  if (listener) listener->on_fc_msg(m, now);
  switch (m.id) {
    case mav::ID_SYS_STATUS: {
      uint16_t mv = m.u16(14);
      if (mv != 0xFFFF) fc.volt = mv / 1000.0f;
      // its own pre-arm checks: one bit in "present", "enabled" and "healthy"
      const uint32_t PREARM = 0x10000000u;
      fc.prearm_known = (m.u32(0) & PREARM) && (m.u32(4) & PREARM);
      fc.prearm_ok = (m.u32(8) & PREARM) != 0;
      // which sensors it is set up with (not: whether they answer). Neither flow nor range: no position hold.
      fc.flow_cfg = (m.u32(0) & mav::SENSOR_OPTICAL_FLOW) != 0;
      fc.range_cfg = (m.u32(0) & mav::SENSOR_LASER_POSITION) != 0;
      fc.sensors_known = true;
      fc.sys_ms = now;
      fc.batt_pct = m.i8(30);
      break;
    }
    case mav::ID_ATTITUDE: {
      uint32_t t = m.u32(0);       // the flight controller's clock since it started
      if (fc.boot_ms && t + 3000 < fc.boot_ms) fc.origin_set = false;   // it restarted: its origin is gone
      fc.boot_ms = t ? t : 1;
      fc.roll = m.f32(4); fc.pitch = m.f32(8); fc.yaw = m.f32(12);
      fc.att_ms = now;
      break;
    }
    case mav::ID_LOCAL_POSITION_NED:
      // (it reports a position on optical flow even before it has an origin)
      fc.x = m.f32(4); fc.y = m.f32(8); fc.z = m.f32(12);
      fc.vx = m.f32(16); fc.vy = m.f32(20); fc.vz = m.f32(24);
      fc.pos_ms = now;
      break;
    case mav::ID_GPS_GLOBAL_ORIGIN:
      fc.origin_set = true;
      break;
    case mav::ID_GLOBAL_POSITION_INT:
      // sent with or without a position: its height above where the quad was armed, mm
      fc.baro_h = m.i32(16) / 1000.0f;
      fc.baro_ms = now;
      break;
    case mav::ID_RANGEFINDER:
      fc.range = m.f32(0);
      fc.range_ms = now;
      break;
    case mav::ID_DISTANCE_SENSOR:
      if (m.u8(12) == 25) {        // the one looking down
        fc.range = m.u16(8) / 100.0f;
        fc.range_ms = now;
      }
      break;
    case mav::ID_OPTICAL_FLOW: {
      fc.flow_quality = m.u8(25);
      fc.flow_ms = now;
      float fx = m.f32(26), fy = m.f32(30);          // flow_rate_x, flow_rate_y, rad/s
      float rate = sqrtf(fx * fx + fy * fy);
      if (!isfinite(rate)) rate = 1000.0f;
      fc.flow_rate = rate;
      if (rate > FLOW_FALSE_RADS) fc.flow_false_ms = now;
      break;
    }
    case mav::ID_EKF_STATUS_REPORT:
      fc.ekf_flags = m.u16(20);
      fc.ekf_ms = now;
      break;
    case mav::ID_EXTENDED_SYS_STATE:
      fc.landed = m.u8(1);
      fc.landed_ms = now;
      break;
    case mav::ID_STATUSTEXT: {
      fc.text_severity = m.u8(0);
      int n = 0;
      for (; n < 50 && m.payload[1 + n]; n++) {
        char ch = (char)m.payload[1 + n];
        fc.text[n] = (ch == '"' || ch == '\\' || ch < 32 || ch > 126) ? ' ' : ch;
      }
      fc.text[n] = 0;
      fc.text_ms = now;
      break;
    }
    case mav::ID_COMMAND_ACK: {
      uint16_t cmd = m.u16(0);
      uint8_t res = m.u8(2);
      bool ok = (res == mav::RESULT_ACCEPTED || res == mav::RESULT_IN_PROGRESS);
      if (cmd == mav::CMD_COMPONENT_ARM_DISARM && ok) ack_arm = true;
      if (cmd == mav::CMD_NAV_TAKEOFF && ok) ack_takeoff = true;
      if (!ok && (cmd == mav::CMD_COMPONENT_ARM_DISARM || cmd == mav::CMD_NAV_TAKEOFF ||
                  cmd == mav::CMD_NAV_LAND)) {
        nack_cmd = cmd;
        nack_result = res;
        nack_ms = now;
      }
      break;
    }
    default:
      break;
  }
}

void Pilot::request_streams() {
  static const struct { uint16_t id; uint32_t us; } want[] = {
    {mav::ID_ATTITUDE, 100000}, {mav::ID_LOCAL_POSITION_NED, 100000}, {mav::ID_GLOBAL_POSITION_INT, 100000},
    {mav::ID_RANGEFINDER, 100000}, {mav::ID_DISTANCE_SENSOR, 200000},
    {mav::ID_EKF_STATUS_REPORT, 200000}, {mav::ID_OPTICAL_FLOW, 200000},
    {mav::ID_SYS_STATUS, 500000}, {mav::ID_EXTENDED_SYS_STATE, 500000},
  };
  mav::Msg m;
  for (size_t i = 0; i < sizeof(want) / sizeof(want[0]); i++) {
    mav::make_command_long(&m, fc.sysid, fc.compid, mav::CMD_SET_MESSAGE_INTERVAL,
                           (float)want[i].id, (float)want[i].us);
    send(m);
  }
}

// Without GPS the flight controller has no "here" to count from until it is told
// one, and it will not arm in GUIDED without it.  Tell it once its position filter
// is running, and ask it to say its origin back: that answer (GPS_GLOBAL_ORIGIN) is
// how this code knows it took.  Telling it again when it already has one does nothing.
void Pilot::origin_step(uint32_t now, uint32_t every_ms) {
  if (fc.origin_set) return;
  if (!fresh(fc.ekf_ms, now, 3000) || (fc.ekf_flags & mav::EKF_UNINITIALIZED) ||
      !(fc.ekf_flags & mav::EKF_ATTITUDE))
    return;
  if (origin_try_ms && now - origin_try_ms < every_ms) return;
  origin_try_ms = now;
  mav::Msg m;
  mav::make_set_origin(&m, fc.sysid, lim.origin_lat_e7, lim.origin_lon_e7, 0);
  send(m);
  mav::make_command_long(&m, fc.sysid, fc.compid, mav::CMD_REQUEST_MESSAGE,
                         (float)mav::ID_GPS_GLOBAL_ORIGIN);
  send(m);
}

void Pilot::go(State s, uint32_t now) {
  if (s == st) return;
  // a take-off just asked for, or a quad found already flying: the phone gets its full time from now
  if (s == State::STARTING || (s == State::FLYING && st != State::STARTING)) phone_grace_ms = now;
  st = s;
  st_ms = now;
  out_vx = out_vy = out_vz = out_yaw = 0;
  out_roll = out_pitch = 0;
  out_thrust = 0.5f;
  mvx = mvy = 0;
  yaw_ref_set = false;                                // (the heading to keep is taken afresh from the quad itself)
  jog_f = jog_r = jog_u = jog_t = 0;
  jog_ms = 0;
  ai_live = false;
  ai_ms = 0;
  ai_pause_ms = 0;
  ai_used = false;
  ai_no = 0;
  blind_ms = 0;
  at_leash = at_ceiling = false;
  land_tries = 0;
  land_try_ms = 0;
  if (s == State::STANDBY || s == State::NO_LINK) { home_set = false; nohold = false; }
  if (s == State::NO_LINK) fc.origin_set = false;       // ask again when it is back
}

const char *Pilot::ready(uint32_t now) const {
  if (!link_ok(now)) return "no flight controller";
  if (listener) {                                    // the set-up page is busy, or left a change unchecked
    const char *b = listener->takeoff_block();
    if (b) return b;
  }
  if (st != State::STANDBY) return "not standing by";
  if (fc.armed) return "already armed";
  bool landed = fresh(fc.landed_ms, now, 3000) ? (fc.landed == mav::LANDED_ON_GROUND)
                                               : (fc.sys_status == mav::STATE_STANDBY);
  if (!landed) return "not on the ground";
  if (!phone_ever || now - phone_ms > PHONE_HOVER_MS) return "phone not connected";
  if (no_sensor(now)) {                              // no flow sensor set up: the barometer's height is all there is
    if (!fresh(fc.baro_ms, now, 1500)) return "no height reading from the barometer";
  } else if (!fresh(fc.range_ms, now, 1500)) {
    return "no height reading";
  }
  if (!fresh(fc.att_ms, now, 1500)) return "no attitude reading";
  // The position filter must have reported, and recently. (Until 1 December 2026 a filter
  // that had said nothing yet passed this line: in ArduPilot's simulator that left half a
  // second after the flight controller's start in which a take-off was let through to it.)
  if (!fresh(fc.ekf_ms, now, 3000) ||
      (fc.ekf_flags & mav::EKF_UNINITIALIZED) || !(fc.ekf_flags & mav::EKF_ATTITUDE))
    return "position filter not ready";
  // Standing on the floor the flow sensor is too close to see. Now and then it then reports
  // a large movement that is not there; the flight controller throws such readings away, its
  // position filter restarts every five seconds, and its speed and height estimates wander
  // in between (seen on the bench, 1 December 2026). No take-off from such a state.
  if (fresh(fc.flow_false_ms, now, FLOW_FALSE_HOLD_MS))
    return "flow sensor misreads the floor: lift the quad and set it down again";
  if (fresh(fc.pos_ms, now, 1500) &&
      (fabsf(fc.vx) > 0.15f || fabsf(fc.vy) > 0.15f || fabsf(fc.z) > 0.5f))
    return "position filter not at rest: wait, or set the quad down again";
  // (above 30 V: no pack this quad can carry. The simulator, given a pack of 0 V, reported
  // 65.5 V: a small negative number sent as an unsigned one.)
  if (fc.volt <= 0.5f || fc.volt > 30.0f) return "no battery reading";
  int n = cells();
  if (n > 0 && fc.volt / n < lim.cell_min_takeoff) return "battery too low";
  return 0;
}

const char *Pilot::hint(uint32_t now) const {
  if (!link_ok(now) || st != State::STANDBY) return 0;
  if (!no_sensor(now) && fresh(fc.ekf_ms, now, 3000) && !(fc.ekf_flags & mav::EKF_UNINITIALIZED) &&
      (fc.ekf_flags & mav::EKF_ATTITUDE)) {
    const uint16_t any_pos = mav::EKF_POS_HORIZ_REL | mav::EKF_POS_HORIZ_ABS |
                             mav::EKF_PRED_POS_HORIZ_REL | mav::EKF_PRED_POS_HORIZ_ABS;
    if (!(fc.ekf_flags & any_pos)) return "no position estimate: is the range sensor reading?";
    if (!fc.origin_set) return "position origin not confirmed yet";
  }
  // Its own pre-arm checks (accelerometers settled, battery recognised, ...) take a while after
  // power-on. A warning and not a refusal: the flight controller decides, and gives its reason.
  if (fresh(fc.sys_ms, now, 3000) && fc.prearm_known && !fc.prearm_ok)
    return "the flight controller's own checks have not passed yet";
  return 0;
}

bool Pilot::no_sensor(uint32_t now) const {
  return fc.sensors_known && fresh(fc.sys_ms, now, 3000) && !fc.flow_cfg && !fc.range_cfg;
}

const char *Pilot::takeoff(uint32_t now, bool no_hold_ok) {
  const char *why = ready(now);
  if (why) return why;
  bool ns = no_sensor(now);
  if (ns && !no_hold_ok) return "no flow sensor: agree to fly without position hold first";
  clamp_limits();
  note_keep_ms = 0;
  ack_arm = ack_takeoff = false;
  nack_cmd = 0;
  nack_ms = 0;
  home_set = false;
  stp = ns ? Step::MODE : Step::ORIGIN;              // (without a position there is no origin to give)
  stp_ms = now;
  try_ms = 0;
  go(State::STARTING, now);
  nohold = ns;
  say(ns ? "starting, without position hold" : "starting", now);
  return 0;
}

const char *Pilot::land(uint32_t now, const char *why) {
  if (!link_ok(now)) return "no flight controller";
  if (st == State::PILOT) return "pilot has control";
  if (st == State::STARTING && !fc.armed) {          // not off the ground yet: just call it off
    go(State::STANDBY, now);
    say("take-off cancelled", now);
    return 0;
  }
  if (!fc.armed) return "not flying";
  go(State::LANDING, now);
  say(why, now);
  return 0;
}

const char *Pilot::stop(uint32_t now) {
  jog_f = jog_r = jog_u = jog_t = 0;
  jog_ms = 0;
  track_on = false;
  ai_live = false;
  ai_ms = 0;
  (void)now;
  return 0;
}

const char *Pilot::motors_off(uint32_t now) {
  if (!link_ok(now)) return "no flight controller";
  kill_left = 5;
  kill_ms = 0;
  say("MOTORS OFF sent", now);
  return 0;
}

const char *Pilot::trim(uint32_t now, int f, int r, bool zero) {
  if (!nohold && !no_sensor(now)) return "trim is only for flying without the flow sensor";
  if (zero) { trim_f = trim_r = 0; return 0; }
  trim_f = clampf(trim_f + NH_TRIM_STEP * (f > 0 ? 1 : (f < 0 ? -1 : 0)), -NH_TRIM_MAX, NH_TRIM_MAX);
  trim_r = clampf(trim_r + NH_TRIM_STEP * (r > 0 ? 1 : (r < 0 ? -1 : 0)), -NH_TRIM_MAX, NH_TRIM_MAX);
  return 0;
}

void Pilot::jog(uint32_t now, float fwd, float right, float up, float turn) {
  if (!isfinite(fwd) || !isfinite(right) || !isfinite(up) || !isfinite(turn)) return;
  jog_f = clampf(fwd, -1, 1);
  jog_r = clampf(right, -1, 1);
  jog_u = clampf(up, -1, 1);
  jog_t = clampf(turn, -1, 1);
  jog_ms = now ? now : 1;
}

void Pilot::ai(uint32_t now, bool live, float fwd, float right, float up, float yaw_rate) {
  if (!live || !isfinite(fwd) || !isfinite(right) || !isfinite(up) || !isfinite(yaw_rate)) {
    ai_live = false;
    ai_ms = 0;
    return;
  }
  ai_f = fwd;
  ai_r = right;
  ai_u = up;
  ai_t = yaw_rate;
  ai_live = true;
  ai_ms = now ? now : 1;
}

void Pilot::vision_error(uint32_t now, int code) {
  vis_err = code ? code : -1;
  vis_err_ms = now ? now : 1;
}

void Pilot::vision(uint32_t now, const Box *b, int n, int w, int h) {
  if (w > 0) img_w = w;
  if (h > 0) img_h = h;
  vis_err = 0;
  n_boxes = n > 8 ? 8 : (n < 0 ? 0 : n);
  for (int i = 0; i < n_boxes; i++) boxes[i] = b[i];
  if (lim.flip)                                       // the camera hangs upside down: the picture turned half round
    for (int i = 0; i < n_boxes; i++) {
      boxes[i].cx = (float)img_w - boxes[i].cx;
      boxes[i].cy = (float)img_h - boxes[i].cy;
    }
  vis_ms = now ? now : 1;
  int best = -1;
  for (int i = 0; i < n_boxes; i++) {
    if (boxes[i].score < lim.min_score) continue;
    if (track_cls >= 0 && boxes[i].cls != track_cls) continue;
    if (best < 0 || boxes[i].score > boxes[best].score) best = i;
  }
  if (best >= 0) {
    target = boxes[best];
    target_ms = vis_ms;
    have_target = true;
  }
}

// ---- arming and taking off, one step at a time --------------------------------
void Pilot::start_step(uint32_t now) {
  mav::Msg m;
  auto next = [&](Step s) { stp = s; stp_ms = now; try_ms = 0; };
  auto fail = [&](const char *why) {
    char buf[96];
    if (fresh(fc.text_ms, now, 4000)) snprintf(buf, sizeof(buf), "%.30s: %.50s", why, fc.text);
    else snprintf(buf, sizeof(buf), "%.60s", why);
    if (fc.armed) {                                   // still on the ground: an ordinary disarm
      mav::make_command_long(&m, fc.sysid, fc.compid, mav::CMD_COMPONENT_ARM_DISARM, 0);
      send(m);
    }
    // if it did arm, see it safely down and disarmed before standing by again
    go(fc.armed ? (fc.mode == my_mode() ? State::LANDING : State::PILOT) : State::STANDBY, now);
    note_keep_ms = 0;
    say(buf, now);
    note_keep_ms = now + 6000;                          // "landed" and the like do not wipe the reason out
    if (stp == Step::ARM) fc.origin_set = false;        // make sure of the origin again before the next try
  };
  // once GUIDED (without position hold: GUIDED_NOGPS) has been reached, any other mode means somebody else took over
  if (stp > Step::MODE && fc.mode != my_mode()) {
    go(fc.armed ? (fc.mode == mav::MODE_LAND ? State::LANDING : State::PILOT) : State::STANDBY, now);
    say("mode changed during take-off", now);
    return;
  }
  switch (stp) {
    case Step::ORIGIN:
      // normally done long before, while standing by; if not, try for three seconds and
      // go on anyway: the flight controller says so itself if it will not arm for it
      if (fc.origin_set || now - stp_ms > 3000) { next(Step::MODE); break; }
      origin_step(now, 500);
      break;
    case Step::MODE:
      if (fc.armed) { fail("armed by someone else"); break; }
      if (fc.mode == my_mode()) { next(Step::ARM); break; }
      if (now - stp_ms > 3000) { fail(nohold ? "GUIDED_NOGPS refused" : "GUIDED refused"); break; }
      if (try_ms == 0 || now - try_ms >= 500) {
        mav::make_set_mode(&m, fc.sysid, my_mode());
        send(m);
        try_ms = now;
      }
      break;
    case Step::ARM:
      if (fc.armed) { next(Step::TAKEOFF); break; }
      // its reason comes as a message just after the refusal: wait a moment for it
      if (nack_cmd == mav::CMD_COMPONENT_ARM_DISARM) {
        if (now - nack_ms >= 500) fail("would not arm");
        break;
      }
      if (now - stp_ms > 5000) { fail("would not arm"); break; }
      if (try_ms == 0 || now - try_ms >= 1500) {
        mav::make_command_long(&m, fc.sysid, fc.compid, mav::CMD_COMPONENT_ARM_DISARM, 1);
        send(m);
        try_ms = now;
      }
      break;
    case Step::TAKEOFF:
      if (!fc.armed) { fail("disarmed before take-off"); break; }
      if (nohold) {                                   // no take-off command works without a position: the climb is flown from here
        yaw_ref = fc.yaw;
        yaw_ref_set = true;
        next(Step::CLIMB);
        say("climbing", now);
        break;
      }
      if (ack_takeoff) { next(Step::CLIMB); say("climbing", now); break; }
      // a refusal is tried again for a few seconds: just after arming the flight
      // controller may not be ready to start its motors yet
      if (now - stp_ms > 5000) {
        fail(nack_cmd == mav::CMD_NAV_TAKEOFF ? "take-off refused" : "take-off not answered");
        break;
      }
      if (try_ms == 0 || now - try_ms >= 700) {
        mav::make_command_long(&m, fc.sysid, fc.compid, mav::CMD_NAV_TAKEOFF,
                               0, 0, 0, 0, 0, 0, lim.takeoff_alt);
        send(m);
        try_ms = now;
      }
      break;
    case Step::CLIMB:
      if (!fc.armed) { go(State::STANDBY, now); say("disarmed during take-off", now); break; }
      if (nohold) {
        // Level, the heading it stands with, climbing: the flight controller starts its motors on the
        // first climb rate above nothing and lifts off by itself. The height is the barometer's.
        if (now - sp_ms >= SETPOINT_MS) { sp_ms = now; send_attitude(now, trim_r, -trim_f, lim.max_climb); }
        if (fresh(fc.baro_ms, now, 1000) && fc.baro_h >= 0.8f * lim.takeoff_alt) {
          go(State::FLYING, now);
          say("flying, no position hold", now);
          break;
        }
        if (now - stp_ms > CLIMB_MS) {
          bool standing = fresh(fc.landed_ms, now, 3000) && fc.landed == mav::LANDED_ON_GROUND &&
                          fresh(fc.baro_ms, now, 1000) && fc.baro_h < LIFTED_M;
          if (standing) { fail("did not lift off"); break; }
          go(State::FLYING, now);
          say("flying, no position hold", now);
        }
        break;
      }
      if (!home_set && fresh(fc.pos_ms, now, 1000)) {
        home_x = fc.x; home_y = fc.y; home_set = true;
      }
      // no set points while it climbs: the flight controller is doing the take-off
      if (fresh(fc.range_ms, now, 1000) && fc.range >= 0.8f * lim.takeoff_alt) {
        go(State::FLYING, now);
        say("flying", now);
        break;
      }
      if (now - stp_ms > CLIMB_MS) {
        // Still standing after eight seconds: the flight controller held the take-off back
        // ("Takeoff blocked: ESC RPM out of range" when TKOFF_RPM_MIN is set and a motor does
        // not turn), or the quad cannot lift. Until 2 December 2026 this step said "flying"
        // here whatever the height: in ArduPilot's simulator the page then showed "flying"
        // for five seconds over a quad idling on the floor, and its reason was lost. Now it
        // is called off, with the flight controller's own words. The disarm sent is the
        // ordinary one, which the flight controller refuses if it is in the air.
        bool standing = fresh(fc.landed_ms, now, 3000) && fc.landed == mav::LANDED_ON_GROUND &&
                        fresh(fc.range_ms, now, 1000) && fc.range < LIFTED_M;
        if (standing) { fail("did not lift off"); break; }
        go(State::FLYING, now);
        say("flying", now);
      }
      break;
  }
}

// ---- in the air, in GUIDED: ten velocity set points a second ------------------
void Pilot::fly(uint32_t now) {
  uint32_t phone_last = (phone_ever && phone_ms > phone_grace_ms) ? phone_ms : phone_grace_ms;
  if (now - phone_last > PHONE_LAND_MS) { land(now, "phone lost: landing"); return; }
  if (now - sp_ms < SETPOINT_MS) return;
  sp_ms = now;

  bool phone_ok = phone_ever && now - phone_ms <= PHONE_HOVER_MS;
  float f = 0, r = 0, u = 0, t = 0;
  if (phone_ok && fresh(jog_ms, now, JOG_HOLD_MS)) { f = jog_f; r = jog_r; u = jog_u; t = jog_t; }
  float vx = f * lim.max_speed, vy = r * lim.max_speed;
  float vz = -u * lim.max_climb;                      // down is positive
  float yr = t * lim.max_yaw_rate;

  // the camera: turn to face the target, and if asked keep it the same size
  if (track_on && phone_ok && have_target && fresh(target_ms, now, TARGET_HOLD_MS)) {
    float ex = (target.cx - img_w * 0.5f) / (img_w * 0.5f);
    if (fabsf(ex) < lim.track_deadband) ex = 0;
    if (fabsf(t) < 0.05f) yr = clampf(lim.track_gain * ex, -lim.max_yaw_rate, lim.max_yaw_rate);
    if (lim.keep_distance && fabsf(f) < 0.05f) {
      float e = lim.target_size - target.h / (float)img_h;      // too small: go nearer
      if (fabsf(e) < 0.05f) e = 0;
      vx = clampf(1.0f * e, -lim.approach_speed, lim.approach_speed);
    }
  }

  // A participant's code: flown only if it was wished for just now and everything it leans
  // on is in order. In every other case nothing of it is used and the quad holds still.
  ai_used = false;
  ai_no = 0;
  bool jogging = (fabsf(f) + fabsf(r) + fabsf(u) + fabsf(t)) > 0.02f;
  if (jogging) ai_pause_ms = now;                     // the pilot's own hand wins, and for a moment after
  if (ai_live && fresh(ai_ms, now, AI_HOLD_MS)) {
    const uint16_t have_pos = mav::EKF_POS_HORIZ_REL | mav::EKF_POS_HORIZ_ABS;
    if (!phone_ok) ai_no = "phone not connected";
    else if (jogging || (ai_pause_ms && now - ai_pause_ms < AI_PAUSE_MS)) ai_no = "the pilot is steering";
    else if (track_on) ai_no = "Track is on";
    else if (!fresh(fc.pos_ms, now, 1000) || !fresh(fc.att_ms, now, 1000)) ai_no = "no position reading";
    else if (!fresh(fc.ekf_ms, now, 1500) || !(fc.ekf_flags & have_pos) ||
             (fc.ekf_flags & mav::EKF_CONST_POS_MODE)) ai_no = "position estimate not good";
    else if (!fresh(fc.range_ms, now, 1000)) ai_no = "no height reading";
    else if (fc.range < lim.min_alt - 0.10f) ai_no = "too low";
    else {
      float af = ai_f, ar = ai_r;
      float sp = sqrtf(af * af + ar * ar);
      if (sp > lim.max_speed) { af *= lim.max_speed / sp; ar *= lim.max_speed / sp; }
      vx = af;
      vy = ar;
      vz = -clampf(ai_u, -lim.max_climb, lim.max_climb);          // down is positive
      yr = clampf(ai_t, -lim.max_yaw_rate, lim.max_yaw_rate);
      ai_used = true;
    }
  }

  // no fresh position or heading: no sideways motion at all
  bool pos_ok = fresh(fc.pos_ms, now, 1000) && fresh(fc.att_ms, now, 1000);
  at_leash = false;
  if (!pos_ok) {
    vx = vy = 0;
  } else {
    if (!home_set) { home_x = fc.x; home_y = fc.y; home_set = true; }
    float dx = fc.x - home_x, dy = fc.y - home_y;
    float dist = sqrtf(dx * dx + dy * dy);
    float room = lim.leash - dist;                    // leash still to go, m
    if (room < LIMIT_NEAR) at_leash = true;
    if (dist > 0.05f) {                               // (nearer the spot than that there is no "outwards")
      float c = cosf(fc.yaw), s = sinf(fc.yaw);
      float vn = vx * c - vy * s, ve = vx * s + vy * c;
      float ux = dx / dist, uy = dy / dist;
      float out = vn * ux + ve * uy;                  // speed away from the take-off spot
      float most = room > 0 ? LIMIT_GAIN * room : 0;  // slower outwards the nearer the end, nothing at it
      bool changed = false;
      if (out > most) { vn -= (out - most) * ux; ve -= (out - most) * uy; changed = true; }
      if (dist > lim.leash + 0.10f) { vn -= 0.15f * ux; ve -= 0.15f * uy; changed = true; }   // and a gentle pull back
      if (changed) {                                  // (untouched, a request goes out exactly as it came)
        vx = vn * c + ve * s;
        vy = -vn * s + ve * c;
      }
    }
  }

  // the height band, by the range sensor
  at_ceiling = false;
  if (fresh(fc.range_ms, now, 1000)) {
    float up_room = lim.max_alt - fc.range, down_room = fc.range - lim.min_alt;
    if (up_room < LIMIT_NEAR) at_ceiling = true;
    if (vz < 0) {                                     // climbing (down is positive): slower towards the top
      float most = up_room > 0 ? LIMIT_GAIN * up_room : 0;
      if (-vz > most) vz = most > 0 ? -most : 0;
    } else if (vz > 0) {                              // descending: slower towards the lowest height
      float most = down_room > 0 ? LIMIT_GAIN * down_room : 0;
      if (vz > most) vz = most;
    }
    if (fc.range > lim.max_alt + 0.15f) vz = 0.10f;   // well above the band: come down gently
  } else if (vz < 0) {
    vz = 0;                                           // no height reading: no climbing
  }

  mav::Msg m;
  mav::make_velocity_body(&m, now, fc.sysid, fc.compid, vx, vy, vz, yr);
  send(m);
  out_vx = vx; out_vy = vy; out_vz = vz; out_yaw = yr;
}

void Pilot::send_attitude(uint32_t now, float roll, float pitch, float climb) {
  float thrust = 0.5f + clampf(climb, -NH_CLIMB_FULL, NH_CLIMB_FULL) / (2.0f * NH_CLIMB_FULL);
  mav::Msg m;
  mav::make_attitude_target(&m, now, fc.sysid, fc.compid, roll, pitch, yaw_ref, thrust);
  send(m);
  out_roll = roll; out_pitch = pitch; out_thrust = thrust;
}

// ---- in the air with no position hold, in GUIDED_NOGPS: ten attitude targets a second ----
void Pilot::fly_nohold(uint32_t now) {
  uint32_t phone_last = (phone_ever && phone_ms > phone_grace_ms) ? phone_ms : phone_grace_ms;
  if (now - phone_last > PHONE_LAND_MS) { land(now, "phone lost: landing"); return; }
  if (now - sp_ms < SETPOINT_MS) return;
  float dt = (now - sp_ms) / 1000.0f;
  if (dt > 0.3f) dt = 0.3f;                           // (a long gap is not made up for in one step)
  sp_ms = now;

  bool phone_ok = phone_ever && now - phone_ms <= PHONE_HOVER_MS;
  float f = 0, r = 0, u = 0, t = 0;
  if (phone_ok && fresh(jog_ms, now, JOG_HOLD_MS)) { f = jog_f; r = jog_r; u = jog_u; t = jog_t; }
  float yr = t * lim.max_yaw_rate;
  // the camera may still turn the quad to face its target; it never moves it to and fro here
  if (track_on && phone_ok && have_target && fresh(target_ms, now, TARGET_HOLD_MS) && fabsf(t) < 0.05f) {
    float ex = (target.cx - img_w * 0.5f) / (img_w * 0.5f);
    if (fabsf(ex) < lim.track_deadband) ex = 0;
    yr = clampf(lim.track_gain * ex, -lim.max_yaw_rate, lim.max_yaw_rate);
  }
  // A participant's code is never flown here: what it asks for is a speed, and nothing on this
  // quad can make a speed true or keep the quad inside its box.
  ai_used = false;
  ai_no = (ai_live && fresh(ai_ms, now, AI_HOLD_MS)) ? "no flow sensor: your code is not flown" : 0;

  bool att_ok = fresh(fc.att_ms, now, 1000);
  // the heading: the one asked for turns at the rate asked for, and never runs far ahead of the quad
  if (!yaw_ref_set) { yaw_ref = fc.yaw; yaw_ref_set = true; }
  yaw_ref += yr * dt;
  if (att_ok) yaw_ref = fc.yaw + clampf(remainderf(yaw_ref - fc.yaw, 6.2831853f), -NH_YAW_LEAD, NH_YAW_LEAD);
  // the counted speed is kept in the quad's own frame, so it turns as the quad is turned
  float c = cosf(yr * dt), s = sinf(yr * dt);
  float bx = mvx * c + mvy * s, by = -mvx * s + mvy * c;
  // tip toward the speed asked for, by the counted speed: with the sticks let go that is a tip back
  float ax = NH_GAIN * (f * lim.max_speed - bx), ay = NH_GAIN * (r * lim.max_speed - by);
  const float a_max = GRAVITY * tanf(NH_TILT_MAX);
  float a = sqrtf(ax * ax + ay * ay);
  if (a > a_max) { ax *= a_max / a; ay *= a_max / a; }
  if (!att_ok) ax = ay = 0;                           // no attitude reading: level, nothing else
  mvx = bx + (ax - bx / NH_DRAG_S) * dt;
  mvy = by + (ay - by / NH_DRAG_S) * dt;
  // nose down goes forward, right side down goes right; the trim is what counts as level
  float pitch = -atanf(ax / GRAVITY) - trim_f, roll = atanf(ay / GRAVITY) + trim_r;

  // the height band, as well as the barometer knows the height (it sees no floor)
  float climb = u * lim.max_climb;
  at_leash = false;
  at_ceiling = false;
  if (fresh(fc.baro_ms, now, 1000)) {
    float up_room = lim.max_alt - fc.baro_h, down_room = fc.baro_h - lim.min_alt;
    if (up_room < LIMIT_NEAR) at_ceiling = true;
    if (climb > 0) {
      float most = up_room > 0 ? LIMIT_GAIN * up_room : 0;
      if (climb > most) climb = most;
    } else if (climb < 0) {
      float most = down_room > 0 ? LIMIT_GAIN * down_room : 0;
      if (-climb > most) climb = -most;
    }
    if (fc.baro_h > lim.max_alt + 0.15f) climb = -0.10f;          // well above the band: come down gently
  } else if (climb > 0) {
    climb = 0;                                        // no height reading: no climbing
  }
  send_attitude(now, roll, pitch, climb);
  out_vx = f * lim.max_speed; out_vy = r * lim.max_speed; out_vz = -climb; out_yaw = yr;
}

void Pilot::step(uint32_t now) {
  if (now == 0) now = 1;
  mav::Msg m;

  // Nothing heard from the flight controller: say nothing at all.  Its own
  // failsafes then act: velocity set points lapse and it stops, and after its
  // GCS failsafe time without this heartbeat it lands.
  if (!link_ok(now)) {
    if (st != State::NO_LINK) { go(State::NO_LINK, now); say("flight controller link lost", now); }
    txlen = 0;
    kill_left = 0;
    return;
  }

  if (hb_ms == 0 || now - hb_ms >= 1000) {
    mav::make_heartbeat(&m);
    send(m);
    hb_ms = now;
  }

  // ask for the messages needed, again every few seconds while any is missing
  bool have_all = fresh(fc.att_ms, now, 1500) && fresh(fc.ekf_ms, now, 1500) &&
                  (no_sensor(now) ? fresh(fc.baro_ms, now, 1500) : fresh(fc.range_ms, now, 1500));
  if (!have_all && (streams_ms == 0 || now - streams_ms >= 3000)) {
    request_streams();
    streams_ms = now;
  }

  // motors off: asked for by the phone, sent five times
  if (kill_left > 0 && (kill_ms == 0 || now - kill_ms >= 100)) {
    mav::make_command_long(&m, fc.sysid, fc.compid, mav::CMD_COMPONENT_ARM_DISARM,
                           0, mav::FORCE_DISARM_MAGIC);
    send(m);
    kill_ms = now;
    kill_left--;
  }

  // The set-up page is running a step that commands the flight controller itself (settings,
  // a calibration, the motor test, which makes the board report "armed" while a motor turns).
  // Hands off: no origin, no mode, no set point, and no reading of "armed" as a take-off. The
  // set-up page works only on a quad standing disarmed on the ground, so standing by is the truth.
  // Motors off (above) still goes out.
  if (listener && listener->hold_pilot()) {
    if (st != State::STANDBY) go(State::STANDBY, now);
    return;
  }

  switch (st) {
    case State::NO_LINK:
      // the link is back: see what the flight controller is doing and fall in with it
      if (!fc.armed) go(State::STANDBY, now);
      else if (fc.mode == mav::MODE_GUIDED) { go(State::FLYING, now); say("link back: hovering", now); }
      else if (fc.mode == mav::MODE_GUIDED_NOGPS && no_sensor(now)) { nohold = true; go(State::FLYING, now); say("link back: level, no position hold", now); }
      else if (fc.mode == mav::MODE_LAND) go(State::LANDING, now);
      else go(State::PILOT, now);
      break;

    case State::STANDBY:
      if (fc.armed) {
        if (fc.mode == mav::MODE_GUIDED) { go(State::FLYING, now); say("armed in GUIDED: hovering", now); }
        else if (fc.mode == mav::MODE_GUIDED_NOGPS && no_sensor(now)) { nohold = true; go(State::FLYING, now); say("armed in GUIDED_NOGPS: level, no position hold", now); }
        else if (fc.mode == mav::MODE_LAND) go(State::LANDING, now);
        else { go(State::PILOT, now); say("pilot has control", now); }
      } else if (!no_sensor(now)) {
        origin_step(now, 1000);                       // (a quad with no position has no use for an origin)
      }
      break;

    case State::STARTING:
      // the phone went quiet while it was starting: call it off, or land if it is already armed
      if (now - ((phone_ever && phone_ms > phone_grace_ms) ? phone_ms : phone_grace_ms) > PHONE_LAND_MS) {
        land(now, "phone lost: landing");
        break;
      }
      start_step(now);
      break;

    case State::FLYING:
      if (!fc.armed) { go(State::STANDBY, now); say("disarmed", now); break; }
      if (fc.mode == mav::MODE_LAND) { go(State::LANDING, now); say("flight controller is landing", now); break; }
      if (fc.mode != my_mode()) { go(State::PILOT, now); say("pilot has control", now); break; }
      {
        // Blind: no height reading, or no position and heading, from the flight controller. While
        // that lasts only "hold still" goes out (see fly()), and the leash and the height band
        // cannot be kept. After five seconds of it the quad is brought down.
        // (Without position hold there is no position to lose: there it is the barometer's height and the attitude.)
        bool seeing = nohold ? (fresh(fc.baro_ms, now, 1000) && fresh(fc.att_ms, now, 1000))
                             : (fresh(fc.range_ms, now, 1000) && fresh(fc.pos_ms, now, 1000) && fresh(fc.att_ms, now, 1000));
        if (seeing) blind_ms = 0;
        else if (!blind_ms) blind_ms = now;
        else if (now - blind_ms >= BLIND_LAND_MS) {
          bool nh = nohold;
          go(State::LANDING, now);
          say(nh ? "no height or attitude reading for 5 s: landing" : "no height or position reading for 5 s: landing", now);
          break;
        }
      }
      if (nohold) fly_nohold(now);
      else fly(now);
      break;

    case State::LANDING:
      if (!fc.armed) { go(State::STANDBY, now); say("landed", now); break; }
      if (fc.mode == mav::MODE_LAND) break;           // coming down: nothing to add
      if (fc.mode != my_mode()) { go(State::PILOT, now); say("pilot has control", now); break; }
      if (land_try_ms == 0 || now - land_try_ms >= 1000) {
        if (land_tries < 3) {
          mav::make_command_long(&m, fc.sysid, fc.compid, mav::CMD_NAV_LAND);
        } else {
          mav::make_set_mode(&m, fc.sysid, mav::MODE_LAND);
        }
        send(m);
        land_tries++;
        land_try_ms = now;
      }
      break;

    case State::PILOT:
      // hands off: heartbeat only, until the flight controller is back in GUIDED or disarmed
      if (!fc.armed) { go(State::STANDBY, now); say("disarmed", now); }
      else if (fc.mode == mav::MODE_GUIDED) { go(State::FLYING, now); say("GUIDED again: hovering", now); }
      else if (fc.mode == mav::MODE_GUIDED_NOGPS && no_sensor(now)) { nohold = true; go(State::FLYING, now); say("GUIDED_NOGPS again: level, no position hold", now); }
      else if (fc.mode == mav::MODE_LAND) go(State::LANDING, now);
      break;
  }
}

int Pilot::state_json(char *out, int max, uint32_t now) const {
  const char *why = ready(now);
  const char *tip = hint(now);
  bool rng = fresh(fc.range_ms, now, 1500), pos = fresh(fc.pos_ms, now, 1500);
  float dist = 0;
  if (pos && home_set) dist = sqrtf((fc.x - home_x) * (fc.x - home_x) + (fc.y - home_y) * (fc.y - home_y));
  int n = snprintf(out, (size_t)max,
    "{\"link\":%d,\"state\":\"%s\",\"mode\":\"%s\",\"armed\":%d,\"ready\":\"%s\",\"hint\":\"%s\","
    "\"volt\":%.2f,\"cells\":%d,\"alt\":%.2f,\"altok\":%d,\"flowq\":%d,\"flowok\":%d,\"ekf\":%d,\"ekfok\":%d,"
    "\"posok\":%d,\"pos\":[%.2f,%.2f],\"origin\":%d,\"dist\":%.2f,\"yaw\":%.1f,\"leash\":%d,\"ceil\":%d,"
    "\"cmd\":[%.2f,%.2f,%.2f,%.2f],\"track\":%d,\"cls\":%d,\"phone\":%d,"
    "\"fcmsg\":\"%s\",\"fcage\":%ld,\"note\":\"%s\",\"noteage\":%ld,"
    "\"lim\":{\"alt\":%.2f,\"maxalt\":%.2f,\"speed\":%.2f,\"leash\":%.2f,\"score\":%d,\"dist\":%d,\"flip\":%d},"
    "\"img\":[%d,%d],\"visage\":%ld,\"viserr\":%d,\"tgt\":%d,\"aiuse\":%d,\"aino\":\"%s\","
    "\"nosensor\":%d,\"nohold\":%d,\"balt\":%.2f,\"baltok\":%d,\"tilt\":[%.1f,%.1f],\"trim\":[%.2f,%.2f],\"det\":[",
    link_ok(now) ? 1 : 0, state_name(), mode_name(fc.mode), fc.armed ? 1 : 0, why ? why : "",
    tip ? tip : "",
    fc.volt, cells(), rng ? fc.range : 0.0f, rng ? 1 : 0,
    fc.flow_quality, fresh(fc.flow_ms, now, 1500) ? 1 : 0, fc.ekf_flags, fresh(fc.ekf_ms, now, 3000) ? 1 : 0,
    pos ? 1 : 0, pos ? fc.x : 0.0f, pos ? fc.y : 0.0f, fc.origin_set ? 1 : 0, dist,
    fc.yaw * 57.29578f, at_leash ? 1 : 0, at_ceiling ? 1 : 0,
    out_vx, out_vy, out_vz, out_yaw, track_on ? 1 : 0, track_cls,
    (phone_ever && now - phone_ms <= PHONE_HOVER_MS) ? 1 : 0,
    fc.text, fc.text_ms ? (long)(now - fc.text_ms) : -1L, note, note_ms ? (long)(now - note_ms) : -1L,
    lim.takeoff_alt, lim.max_alt, lim.max_speed, lim.leash, lim.min_score, lim.keep_distance ? 1 : 0,
    lim.flip ? 1 : 0, img_w, img_h, vis_ms ? (long)(now - vis_ms) : -1L,
    fresh(vis_err_ms, now, 3000) ? vis_err : 0,
    (have_target && fresh(target_ms, now, TARGET_HOLD_MS)) ? 1 : 0,
    (st == State::FLYING && ai_used) ? 1 : 0, (st == State::FLYING && ai_no) ? ai_no : "",
    no_sensor(now) ? 1 : 0, nohold ? 1 : 0, fresh(fc.baro_ms, now, 1500) ? fc.baro_h : 0.0f,
    fresh(fc.baro_ms, now, 1500) ? 1 : 0, out_roll * 57.29578f, out_pitch * 57.29578f,
    trim_f * 57.29578f, trim_r * 57.29578f);
  if (n < 0 || n >= max) return 0;
  bool vis_fresh = fresh(vis_ms, now, 1000);
  for (int i = 0; vis_fresh && i < n_boxes; i++) {
    int k = snprintf(out + n, (size_t)(max - n), "%s[%.0f,%.0f,%.0f,%.0f,%d,%d]", i ? "," : "",
                     boxes[i].cx, boxes[i].cy, boxes[i].w, boxes[i].h, boxes[i].score, boxes[i].cls);
    if (k < 0 || n + k >= max) return 0;
    n += k;
  }
  int k = snprintf(out + n, (size_t)(max - n), "]}");
  if (k < 0 || n + k >= max) return 0;
  return n + k;
}

}  // namespace hf

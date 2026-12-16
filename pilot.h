// pilot: everything the companion decides.
// (HF150 companion 1.2, proven on the bench 30 November and 1 December 2026, plus the one
// guarded input for a participant's code and two more reasons to refuse a take-off.)
//
// It reads the flight controller's MAVLink, the phone's requests and the camera's
// detections, and writes MAVLink back.  Plain C++ with no Arduino in it: the same
// file runs on a computer against a simulated flight controller (tests/).
//
// The rule it keeps ("strict guided"):
//   - it flies the quad only through GUIDED mode set points;
//   - it sets GUIDED itself only while the quad is disarmed on the ground;
//   - if the flight controller is armed in any other mode, somebody with a
//     transmitter has taken over: it sends no commands at all, only its heartbeat;
//   - the only other thing it ever asks for is LAND, or motors off.
//
// One exception, the owner's choice of 12 December 2026 ("fly without it"): a quad whose flight
// controller is set up with NO flow and range sensor (FLOW_TYPE 0 and RNGFND1_TYPE 0: its status
// then lists neither as present) has no position estimate, and GUIDED will not arm. Such a quad,
// and only such a quad, is flown through GUIDED_NOGPS: a level attitude tipped a few degrees, a
// heading and a climb rate, ten times a second. Nothing holds it in place: it drifts, and the
// person at the phone holds it by hand. There is no leash, and the height band is kept only as
// well as the barometer knows the height. A participant's code is never flown on such a quad.
// A quad that HAS the sensor set up and hears nothing from it is not such a quad: it does not
// take off, and one that loses the sensor in flight is landed, exactly as before.
#pragma once
#include <stdint.h>
#include "mavlite.h"

namespace hf {

struct Limits {
  float takeoff_alt = 0.8f;       // m above the floor
  float min_alt = 0.35f;          // m: no jogging down below this, use Land
  float max_alt = 1.1f;           // m: no climbing above this (the workshop's net is 5 ft, 1.52 m, high)
  float max_speed = 0.30f;        // m/s, forward and sideways
  float max_climb = 0.25f;        // m/s
  float max_yaw_rate = 0.6f;      // rad/s
  float leash = 1.0f;             // m from the take-off point, in any direction
  // camera tracking
  float track_gain = 0.8f;        // rad/s of turn when the target is at the picture's edge
  float track_deadband = 0.08f;   // part of half the picture's width with no turn
  uint8_t min_score = 60;         // detections below this are ignored
  bool keep_distance = false;     // also move to and fro to hold the target's size
  float target_size = 0.45f;      // the target's height as part of the picture's
  float approach_speed = 0.15f;   // m/s at most, to and fro
  // The camera is mounted upside down. Every picture's result is then turned half round before
  // anything looks at it: the boxes the page draws, the turn that Track makes, and (in the sketch,
  // with aibox's frame_turn) what a participant's code is told. To the right of the quad is to the
  // right in the picture again, and up is up. The page turns the picture itself the same way.
  bool flip = false;
  // battery
  float cell_min_takeoff = 3.6f;  // V per cell needed to take off
  uint8_t cells = 0;              // 0: work it out from the voltage
  // Where "here" is, for the flight controller's position filter.  Without GPS it only
  // needs some place to count from: any real latitude and longitude will do, but not 0, 0.
  int32_t origin_lat_e7 = 100000000;    // 10.0 degrees north
  int32_t origin_lon_e7 = 100000000;    // 10.0 degrees east
};

// hard ceilings: the phone cannot set a limit past these
struct Caps {
  // The workshop flies inside a net 5 ft (1.52 m) high and 10 ft (3.05 m) long: nothing set on
  // the phone, and nothing a participant's code asks for, can take the quad above 1.2 m or
  // further than 1.2 m from where it took off (the middle of the net).
  float max_alt = 1.2f, max_speed = 0.5f, max_climb = 0.4f, max_yaw_rate = 1.0f, leash = 1.2f;
};

enum class State : uint8_t {
  NO_LINK,    // nothing heard from the flight controller
  STANDBY,    // disarmed on the ground
  STARTING,   // arming and taking off
  FLYING,     // in GUIDED, this code is flying it
  LANDING,    // LAND mode, coming down
  PILOT,      // armed in a mode this code did not ask for: hands off
};

struct Box {
  float cx, cy, w, h;   // centre and size, in the picture's pixels
  uint8_t score;        // 0 to 100
  uint8_t cls;          // class number of the model
};

struct Telemetry {
  uint8_t sysid = 1, compid = 1;
  uint32_t last_heartbeat_ms = 0, last_any_ms = 0;
  bool seen = false;
  uint32_t mode = 0;
  bool armed = false;
  uint8_t sys_status = 0;
  float volt = 0;                 // battery, V; 0 = not heard yet
  uint32_t sys_ms = 0;            // when its status last arrived
  bool prearm_known = false;      // it reports on its own pre-arm checks ...
  bool prearm_ok = false;         // ... and they pass
  int8_t batt_pct = -1;
  float yaw = 0, roll = 0, pitch = 0;
  uint32_t att_ms = 0;
  float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0;   // local position, north east down, m
  uint32_t pos_ms = 0;
  float baro_h = 0;               // height above where it was armed, by its barometer and filter, m (no floor is seen)
  uint32_t baro_ms = 0;
  bool sensors_known = false;     // its status has said which sensors it is set up with ...
  bool flow_cfg = true;           // ... a flow sensor
  bool range_cfg = true;          // ... a range sensor looking down
  float range = 0;                // height above the floor from the range sensor, m
  uint32_t range_ms = 0;
  uint8_t flow_quality = 0;
  uint32_t flow_ms = 0;
  float flow_rate = 0;            // size of the flow rate it reports, rad/s
  uint32_t flow_false_ms = 0;     // when it last reported a rate no real movement gives
  uint16_t ekf_flags = 0;
  uint32_t ekf_ms = 0;
  uint8_t landed = mav::LANDED_UNDEFINED;
  uint32_t landed_ms = 0;
  bool origin_set = false;        // it has said its position origin back to us
  uint32_t boot_ms = 0;           // its own clock, to notice a restart
  char text[52] = {0};            // the flight controller's last message
  uint8_t text_severity = 0;
  uint32_t text_ms = 0;
};

// Something else on the companion that listens to the flight controller and may ask the pilot to
// keep its hands off: the set-up page's engine (setup.h). Called under the pilot's own lock.
struct FcListener {
  virtual void on_fc_msg(const mav::Msg &m, uint32_t now) = 0;   // every message the flight controller sends, but its heartbeat
  virtual bool hold_pilot() const = 0;          // true: a set-up step is commanding the flight controller itself
  virtual const char *takeoff_block() const = 0;   // 0, or why no take-off may start now
  virtual ~FcListener() {}
};

// This companion's MAVLink system number.  The flight controller's GCS failsafe
// watches the heartbeat of ONE system, the one named in its SYSID_MYGCS setting
// (MAV_GCS_SYSID from ArduCopter 4.7): that setting must be this number.  It is
// not 255, the number Mission Planner and QGroundControl use, so that a ground
// station left plugged in cannot keep the failsafe quiet when the companion dies.
static const uint8_t COMPANION_SYSID = 240;
static const uint8_t COMPANION_COMPID = 191;      // "onboard computer"

class Pilot {
 public:
  Limits lim;
  Caps caps;
  Telemetry fc;

  // ---- flight controller side
  void rx(uint8_t c, uint32_t now);                 // one byte from the flight controller
  int tx(uint8_t *out, int max);                    // bytes to send to it
  void step(uint32_t now);                          // call 20 times a second or more
  // The set-up page's engine: it hears what the flight controller says, its messages go out
  // through this pilot (one MAVLink identity, one sequence), and while it holds the pilot back
  // the pilot sends only its heartbeat and its stream requests, and stays STANDBY.
  FcListener *listener = nullptr;
  void send_msg(const mav::Msg &m) { send(m); }
  // what arrives on the wire, for the set-up page when nothing makes sense: bytes, whole MAVLink
  // messages, and when a GPS's start-up message (u-blox, B5 62) was last seen, which the flight
  // controller sends while its GPS port is still set for a GPS and not for this companion
  uint32_t raw_bytes = 0, ubx_ms = 0;
  uint32_t good_frames() const { return parser.good; }

  // ---- phone side
  void phone_seen(uint32_t now) { phone_ms = now; phone_ever = true; }
  // Standing on the ground with the motors off, as far as this companion knows. (Code from the
  // page is only taken then.) Without a link the last word on "armed" counts.
  bool on_ground() const { return (st == State::STANDBY || st == State::NO_LINK) && !fc.armed; }
  // Each returns 0 if taken, or a short reason why not.
  // no_hold_ok: the person has just agreed to fly with no position hold. Without it a quad that
  // has no flow sensor set up is not started: the phone asks first.
  const char *takeoff(uint32_t now, bool no_hold_ok = false);
  // The flight controller is set up with neither a flow nor a range sensor (by its own status,
  // heard in the last three seconds). False while that is not known.
  bool no_sensor(uint32_t now) const;
  bool nohold = false;              // this flight is flown without position hold (GUIDED_NOGPS)
  // Without position hold only: what counts as level, shifted a quarter of a degree a step and three
  // degrees at most (f: +1 nose down, -1 nose up; r: +1 right side down, -1 left; zero: back to none).
  // A board that sits a degree out of level slides away faster and faster; no stick can hold against
  // that for long, because a stick is eased off as the counted speed comes up. The trim can.
  // It is kept until the companion restarts. Returns 0 if taken, or why not.
  const char *trim(uint32_t now, int f, int r, bool zero);
  float trim_f = 0, trim_r = 0;     // rad: nose down, right side down
  const char *land(uint32_t now, const char *why = "asked to land");
  const char *stop(uint32_t now);
  const char *motors_off(uint32_t now);
  void jog(uint32_t now, float fwd, float right, float up, float turn);   // each -1 to 1
  void track(bool on, int cls) { track_on = on; track_cls = cls; }
  bool tracking() const { return track_on; }

  // ---- a participant's code ("AI"), through the aibox
  // What it wishes for right now, in the quad's own frame: m/s forward, right and up, and
  // rad/s of turn (clockwise positive). live = false: it wishes for nothing. It has to be
  // said again at least every 300 ms, or it lapses. Whether any of it is flown is decided
  // in fly(): only in the air under this companion, with the phone there, the pilot's own
  // hand idle, Track off, and position, height and the position filter all in order. Then
  // it passes the same speed limits, leash and height band as everything else.
  void ai(uint32_t now, bool live, float fwd, float right, float up, float yaw_rate);
  bool ai_used = false;             // the last set point carried the participant's wish
  const char *ai_no = 0;            // why not, when it was wished for and not flown
  void clamp_limits();

  // ---- camera side
  // img_w, img_h: the picture's size if the camera board said it, else 0
  void vision(uint32_t now, const Box *boxes, int n, int img_w, int img_h);
  // the camera board did not answer (code -1) or refused (its own code)
  void vision_error(uint32_t now, int code);
  void set_picture_size(int w, int h) { if (w > 0) img_w = w; if (h > 0) img_h = h; }

  // ---- for the phone's page
  int state_json(char *out, int max, uint32_t now) const;
  State state() const { return st; }
  const char *state_name() const;
  static const char *mode_name(uint32_t mode);
  const char *ready(uint32_t now) const;            // 0 if a take-off may start, else why not
  // 0, or something the flight controller is likely to refuse a take-off for.
  // It does not stop a take-off: the flight controller has the last word.
  const char *hint(uint32_t now) const;

  // what was last commanded (body frame, m/s and rad/s); for tests and the page
  float out_vx = 0, out_vy = 0, out_vz = 0, out_yaw = 0;
  // without position hold: the tilt last commanded (rad: roll right side down, pitch nose up) and the thrust field
  float out_roll = 0, out_pitch = 0, out_thrust = 0.5f;

 private:
  void on_msg(const mav::Msg &m, uint32_t now);
  void send(const mav::Msg &m);
  void say(const char *s, uint32_t now);
  void request_streams();
  void origin_step(uint32_t now, uint32_t every_ms);
  void fly(uint32_t now);
  void fly_nohold(uint32_t now);
  void send_attitude(uint32_t now, float roll, float pitch, float climb);
  uint32_t my_mode() const { return nohold ? (uint32_t)mav::MODE_GUIDED_NOGPS : (uint32_t)mav::MODE_GUIDED; }
  void start_step(uint32_t now);
  void go(State s, uint32_t now);
  bool fresh(uint32_t t, uint32_t now, uint32_t max_age) const { return t != 0 && now - t <= max_age; }
  bool link_ok(uint32_t now) const;
  int cells() const;

  mav::Parser parser;
  uint8_t prev_byte = 0;
  uint8_t txbuf[1024];
  int txlen = 0;
  uint8_t seq = 0;

  State st = State::NO_LINK;
  uint32_t st_ms = 0;
  enum class Step : uint8_t { ORIGIN, MODE, ARM, TAKEOFF, CLIMB } stp = Step::ORIGIN;
  uint32_t stp_ms = 0, try_ms = 0;
  bool ack_arm = false, ack_takeoff = false;
  uint8_t nack_result = 0;
  uint16_t nack_cmd = 0;
  uint32_t nack_ms = 0, origin_try_ms = 0;

  uint32_t hb_ms = 0, sp_ms = 0, streams_ms = 0, land_try_ms = 0, kill_ms = 0;
  int kill_left = 0, land_tries = 0;
  uint32_t blind_ms = 0;            // in flight without a height reading, or without position and heading, since then (0: seeing)

  bool phone_ever = false;
  uint32_t phone_ms = 0;
  uint32_t phone_grace_ms = 0;    // the phone's silence is counted from here at the earliest
  float jog_f = 0, jog_r = 0, jog_u = 0, jog_t = 0;
  uint32_t jog_ms = 0;

  bool ai_live = false;
  float ai_f = 0, ai_r = 0, ai_u = 0, ai_t = 0;
  uint32_t ai_ms = 0, ai_pause_ms = 0;

  bool track_on = false;
  int track_cls = -1;
  Box boxes[8];
  int n_boxes = 0, img_w = 240, img_h = 240;
  uint32_t vis_ms = 0;
  bool have_target = false;
  Box target{};
  uint32_t target_ms = 0;
  int vis_err = 0;                // 0 fine, -1 no answer, else the board's own code
  uint32_t vis_err_ms = 0;

  // without position hold: the speed the quad should have by the tilts it was given (its own frame,
  // m/s: forward, right), and the heading it is told to keep
  float mvx = 0, mvy = 0, yaw_ref = 0;
  bool yaw_ref_set = false;

  bool home_set = false;
  float home_x = 0, home_y = 0;
  bool at_leash = false, at_ceiling = false;

  char note[96] = {0};            // this code's own last message, for the page
  uint32_t note_ms = 0;
  uint32_t note_keep_ms = 0;      // a reason for a failure stays readable until then
};

}  // namespace hf

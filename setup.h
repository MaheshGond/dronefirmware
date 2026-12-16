// setup: the set-up page's engine. It takes a freshly built quad's flight controller from "it
// runs ArduCopter" to "ready for its first hover", one step at a time, led from the page at /setup:
//
//   1 connect    which firmware and board, and whether they are the tested ones
//   2 settings   the tested settings (golden.h, made from the kit's golden file), card by card,
//                written in two passes with restarts and every one read back
//   3 tilt       nose down reads nose down, right side down reads right side down
//   4 accel      the six positions of an accelerometer calibration, each checked against the board's
//                own readings (hands-on only: nothing is calibrated or written; a board whose own
//                calibration looks never done or out of bounds is refused)
//   5 level      how square the board sits in the frame, measured twice half a turn apart so that
//                a sloping table cancels out (hands-on only: no trim is written)
//   6 sensors    height sensor lifted and lowered; flow sensor against the gyro while rolled and
//                pitched; standing on the floor: range counted good, position estimate, no false flow
//   7 battery    the pack recognised by the battery script; optionally the reading against a meter
//                (compared only: the voltage scale is not changed)
//   8 motors     each output turned on its own (propellers off, quad standing level); the person tips
//                the quad toward the motor that turned and the flight controller's attitude names the
//                corner (never a tap on the page), the person says which way it turned; order and
//                direction put right in the settings; then proven in ArduPilot's own test order the
//                same way, each motor started three times at idle once the quad stands level again
//   9 pre-arm    the checks before every take-off, propellers still off, standing where it will take
//                off: each motor started at idle on its own and its speed read back from the ESC (every
//                motor turns, only the one asked for, none much slower than the others), the battery's
//                charge, then GUIDED and the flight controller's own pre-arm checks
//
// The steps go strictly in order: a step can be started only when every step before it has passed,
// a step that has passed is not done again, and nothing can be skipped (cannot_start). The one
// exception: once all nine have passed, the pre-arm checks may be run again before a flight. A
// failure the pre-arm checks trace to an earlier step (a motor on another output, a calibration the
// flight controller misses) sends the set-up back to that step, which is then done again, and every
// step after it.
//
// The same bench steps as the kit's laptop tool (hf150_fc_session_kit/tools/hf150_fc_setup.py),
// with the same limits, carried over to the quad's own Wi-Fi so that a participant can do them.
// Only the values in golden.h and the motor order and directions that step 8 finds are ever written.
//
// Plain C++ with no Arduino in it, like the pilot: the same file runs against ArduPilot's simulator
// on a computer (tests/sim_sitl.py). It talks through the pilot (Pilot::send_msg), hears the flight
// controller through it (FcListener), and holds the pilot back while a step commands the flight
// controller. It never arms, never sets a flight mode but GUIDED on the ground, and turns a motor
// only in ArduPilot's motor test, at a low throttle, for two seconds, after the person has said the
// propellers are off.
#pragma once
#include <stdint.h>
#include "mavlite.h"
#include "pilot.h"

namespace hf {

enum SuStep : uint8_t {
  SU_CONNECT, SU_SETTINGS, SU_TILT, SU_ACCEL, SU_LEVEL, SU_SENSORS, SU_BATTERY, SU_MOTORS, SU_FINISH,
  SU_COUNT, SU_NONE = 255
};
enum SuResult : uint8_t { R_NONE, R_PASS, R_FAIL, R_WARN };
static const int SU_MAXP = 160;      // settings one list can hold (the golden file has 106)

// ---- pieces with no flight controller in them, tested on their own -------------------------
// The motor test's discovery: for each output 1-4, the corner the person saw turn (0 front right,
// 1 rear right, 2 rear left, 3 front left) and whether it turned clockwise seen from above, with
// the reversal mask in force while they watched. Gives the outputs' functions (33..36) and the
// reversal mask that put ArduCopter's quad X in place: front right anticlockwise, rear right
// clockwise, rear left anticlockwise, front left clockwise. With props_out (a quad whose FRAME_TYPE
// is 3) every one of those directions is the opposite. False (and why) if two outputs went
// to one corner. Bits of the mask above output 4 are left as they were.
bool motor_plan(const uint8_t corner[4], const uint8_t cw[4], uint32_t rv_now, bool props_out, uint8_t fn_new[4],
                uint32_t *rv_new, const char **why);
// whether a value found on the board counts as right for the tested setting of that name, by the
// settings step's own rule (the tested value, a hover thrust learned in flight, FRAME_TYPE 3 for a
// quad built props out); false for a name that is not among the tested settings
bool golden_accepts(const char *name, float v);
// which motor test number (1..4, A..D) turns the output whose function is fn (33..36); 0 if none
int motor_test_number(uint8_t fn);
// The corner a person has tipped the quad toward (0 front right, 1 rear right, 2 rear left, 3 front
// left), from the change of the flight controller's attitude in degrees (roll right side down
// positive, pitch nose up positive); -1 while it is not plainly tipped toward one corner.
int corner_of_tilt(float d_roll, float d_pitch);
// The pre-arm motor check's verdict, from what the ESC said while each corner's motor (0 front right,
// 1 rear right, 2 rear left, 3 front left) was started at idle on its own: the steady speed of the
// output set for that corner (rpm), its peak, and the highest peak of any other output (other).
// R_PASS, R_WARN or R_FAIL with the sentence for the page; *back: the motors must be found again
// (step 8), because another output turned than the one set for that corner.
uint8_t motors_verdict(const uint16_t rpm[4], const uint16_t peak[4], const uint16_t other[4], char *d, int dn, bool *back);
// The step that puts a pre-arm complaint of the flight controller right, if a step does (SU_NONE if not)
uint8_t step_for_complaint(const char *text);
// how the board lies, from the mean accelerometer reading (any unit): the axis (0 x, 1 y, 2 z) and
// sign that carry most of gravity, and that share of the whole (0..1)
void pose_of(float ax, float ay, float az, int *axis, int *sign, float *share);
// ArduPilot's own level formulas (AP_InertialSensor::_calculate_trim): the board's tilt from its
// mean accelerometer reading, radians. pitch_up: nose up positive (AHRS_TRIM_Y);
// right_down: right side down positive (AHRS_TRIM_X).
void board_tilt(float ax, float ay, float az, float *pitch_up, float *right_down);
// The flow sensor against the gyro: sums over samples of the body rate (bx, by) and the flow rate
// (fx, fy), rad/s. Gives the turn from one to the other (degrees: 0 = the sensor sits as the
// settings say, 180 = half a turn round), how well they agree (0..1) and the flow's scale.
struct FlowFit {
  double bb = 0, ff = 0, dot = 0, cross = 0;
  int roll_n = 0, pitch_n = 0, n = 0;
  void add(float bx, float by, float fx, float fy);
  float angle_deg() const;
  float agree() const;
  float scale() const;
};

class Setup : public FcListener {
 public:
  Setup();
  void attach(Pilot *p) { pilot = p; p->listener = this; }

  // ---- FcListener (called by the pilot, under its lock)
  void on_fc_msg(const mav::Msg &m, uint32_t now) override;
  bool hold_pilot() const override;
  const char *takeoff_block() const override;

  // ---- the companion's loop and the page (both under the pilot's lock)
  void step(uint32_t now);
  // query: what follows "/suc?", e.g. "a=start&s=2&t=1733700000000". Answer: {"ok":1} or {"ok":0,"why":".."}
  int command(const char *query, uint32_t now, char *out, int max);
  // the page's whole view; card: the settings card whose lines to include (-1: the one being written,
  // -2: every line that is not as tested)
  int json(char *out, int max, uint32_t now, int card = -1);
  // a line for the flying page: {"st":0|1|2,"why":"..."}: 0 not known yet, 1 set up, 2 not (yet)
  int summary_json(char *out, int max, uint32_t now) const;
  // a plain-text account for an instructor
  int report_text(char *out, int max) const;

  // ---- kept in the XIAO's flash by main.cpp, per flight controller
  bool take_save() { bool s = save_wanted; save_wanted = false; return s; }
  int record_text(char *out, int max) const;       // results, unfinished changes, whose board
  const char *backup_text() const { return bak; }  // settings as they were before this page changed them
  int backup_len() const { return bak_n; }
  void restore(const char *record, const char *backup, int backup_len);

  // The gate: the firmware and board the golden settings were proven on. A test in ArduPilot's
  // simulator, which has no board name of this kind, clears want_board; the firmware still counts.
  const char *want_firmware;
  const char *want_board;

 private:
  // ---- talking
  void send(const mav::Msg &m) { if (pilot) pilot->send_msg(m); }
  void cmd(uint16_t c, float p1 = 0, float p2 = 0, float p3 = 0, float p4 = 0, float p5 = 0, float p6 = 0, float p7 = 0,
           int tries = 3, uint32_t wait_ms = 1500);
  void stream(uint32_t id, int32_t us, uint32_t now);
  void streams_tick(uint32_t now);
  void restore_streams(uint32_t now);  // every rate raised by this engine back to the usual one
  void cmd_tick(uint32_t now);
  // a list of settings read or written a few at a time
  void job_clear(bool write);
  int job_add(const char *name, float want, uint8_t type = mav::PARAM_TYPE_REAL32);
  void job_go(uint32_t now) { jactive = true; jstart = now; (void)jstart; }
  bool job_done() const { return jnext >= jn && jfly == 0; }
  void job_tick(uint32_t now);
  void job_send(int i, uint32_t now);
  int job_find(const char *name) const;
  bool job_got(const char *name, float *v) const;
  // restarting the flight controller: start, then reboot_tick() until it answers 1 (back) or -1 (lost)
  void reboot_start(uint32_t now);
  int reboot_tick(uint32_t now);

  // ---- what the flight controller said
  void on_text(const mav::Msg &m, uint32_t now);
  void ident_tick(uint32_t now);
  bool link(uint32_t now) const;
  bool gate_ok() const;
  const char *gate_why() const;
  int texts_since(uint32_t seq, const char *prefix, char out[][51], int max_n) const;
  bool imu_window(uint32_t now, uint32_t ms, float mean[3], float *spread_g, float *gyro_dps, int *n) const;
  bool att_window(uint32_t now, uint32_t ms, float *roll, float *pitch, float *sd, int *n) const;

  // ---- the steps
  int next_step() const;           // the step to do next: the first not passed (SU_COUNT: all done)
  bool keep_in_order();            // no step counts as passed while one before it has not (true: one was dropped)
  void invalidate_from(uint8_t s); // that step and every one after it are done again
  const char *cannot_start(uint8_t s, uint32_t now) const;
  // The sensor switch, which is not one of the nine steps and may be used at any time on the ground:
  // tell the flight controller that a flow and range sensor is fitted under the quad (the tested four
  // settings) or that none is (FLOW_TYPE 0, RNGFND1_TYPE 0 and the position filter told to use neither).
  // What differs is written, the flight controller restarted, and the four read back. Fitted: step 6's
  // result is dropped, so that the sensor is checked before the quad flies with it. Left out: the quad
  // flies without position hold (pilot.h). Returns 0 if it has begun, or why not.
  const char *sensor_switch(bool fitted, uint32_t now);
  void sensor_tick(uint32_t now);
  void sensor_end(uint8_t r, const char *text);
  uint8_t sw_ph = 0, sw_res = R_NONE;   // 0 idle, 1 reading, 2 writing, 3 restarting, 4 reading back; the last outcome
  bool sw_fitted = false;
  uint32_t sw_ms = 0;
  char sw_msg[100] = "";
  void begin(uint8_t s, uint32_t now);
  void finish(uint8_t r, const char *detail, uint32_t now);
  void cancel(uint32_t now, const char *why);
  void phase(int ph, uint32_t now) { this->ph = ph; ph_ms = now; }
  void say(const char *fmt, ...) __attribute__((format(printf, 2, 3)));
  void warn(const char *fmt, ...) __attribute__((format(printf, 2, 3)));
  void tick_connect(uint32_t now);
  void tick_settings(uint32_t now);
  void tick_tilt(uint32_t now);
  void tick_accel(uint32_t now);
  void tick_level(uint32_t now);
  void tick_sensors(uint32_t now);
  void tick_battery(uint32_t now);
  void tick_motors(uint32_t now);
  void tick_finish(uint32_t now);
  // settings
  void audit_start(uint32_t now);
  void audit_take();
  void write_card(int card, uint32_t now);
  void take_writes();
  void verify_done(uint32_t now);
  void note_backup(const char *name, float old);
  int count_card(int card, int what) const;
  // motors
  const char *spin(int test_no, float pct, float seconds, uint32_t now);
  void spin_tick(uint32_t now);
  void stop_motors();
  int output_of_corner(int corner) const;
  void tilt_reset(uint32_t now);  // the attitude to measure a tip from (the quad standing after a spin)
  void tilt_tick(uint32_t now);   // which corner it is tipped toward, held for 0.6 s
  // records
  void set_dirty(uint8_t bits, bool on);
  uint32_t epoch(uint32_t now) const;
  void reset_results();

  Pilot *pilot = nullptr;

  // identity of the flight controller on the wire
  char fw[48] = "", board[24] = "", uid[28] = "", frame[24] = "";
  bool ident = false;             // its banner's firmware line has come since it last started
  bool ident_done = false;        // ... and the rest of the banner has had time to come
  int ident_tries = 0;
  uint32_t ident_ms = 0, ident_at = 0;
  bool was_link = false;
  uint32_t fc_boot = 0;           // its own clock (ATTITUDE), to notice a restart

  // its messages
  struct Text { char t[51]; uint8_t sev; uint32_t ms; };
  static const int TEXTS = 16;
  Text texts[TEXTS];
  uint32_t text_n = 0;

  // settings being read or written
  enum : uint8_t { J_IDLE, J_SENT, J_GOT, J_NONE };
  struct JItem { const char *name; float want, got; uint8_t type, st, tries; uint32_t sent; };
  JItem job[SU_MAXP];
  int jn = 0, jnext = 0, jfly = 0;
  bool jwrite = false, jactive = false;
  uint32_t jstart = 0;

  // one command at a time
  uint16_t c_cmd = 0;
  float c_p[7] = {0};
  int c_res = -1;                 // -1 waiting, -2 no answer, else MAV_RESULT
  int c_left = 0;
  uint32_t c_sent = 0, c_wait = 1500;
  bool c_active = false;

  // message rates this engine asked for
  struct Stream { uint32_t id; int32_t us; uint32_t asked; };
  Stream streams[6];
  int n_streams = 0;

  // readings
  struct Imu { float ax, ay, az, g; uint32_t ms; };
  static const int IMUS = 64;     // 2.5 s at the 25 a second asked for
  Imu imu[IMUS];
  int imu_i = 0;
  struct Att { float r, p, y; uint32_t ms; };
  static const int ATTS = 30;
  Att att[ATTS];
  int att_i = 0;
  float flow_f[2] = {0, 0}, flow_b[2] = {0, 0};
  uint8_t flow_q = 0;
  uint32_t flow_ms = 0;
  uint16_t rng_cm = 0, rng_min = 0, rng_max = 0;
  uint32_t rng_ms = 0;
  uint16_t esc_rpm[4] = {0, 0, 0, 0};
  uint32_t esc_ms = 0;
  uint32_t acal_pos = 0, acal_ms = 0;
  uint32_t imu_ms = 0;

  // the step being done, and the one last done (the page goes on showing its outcome)
  uint8_t cur = SU_NONE, last = SU_NONE;
  int ph = 0;
  uint32_t ph_ms = 0, step_ms = 0, page_ms = 0;
  uint32_t text_mark = 0;         // texts from here on belong to this step
  char msg[160] = "", err[160] = "";
  bool msg_warn = false;

  // results, kept per board
  struct Res { uint8_t r; uint32_t when; char detail[110]; };
  Res res[SU_COUNT];
  char rec_uid[28] = "";
  uint8_t dirty = 0;              // D_SETTINGS, D_MOTORS: a change made and not yet proven
  bool save_wanted = false;
  char bak[4096];
  int bak_n = 0;
  int64_t epoch_off = 0;          // the phone's clock minus ours, ms (0: not told)

  // restarting the flight controller
  int rb_ph = 0;
  uint32_t rb_ms = 0, rb_boot = 0;

  // ---- per step
  // settings
  uint8_t ist[SU_MAXP];
  float igot[SU_MAXP];
  uint8_t itype[SU_MAXP];
  int set_card = -1, batt_cells_seen = 0;
  bool set_wrote = false, set_apply = false;
  uint8_t set_done = 0;           // the cards the person has answered and the board confirmed, this time
  // tilt
  float tb_r = 0, tb_p = 0, tl_r = 0, tl_p = 0, t_dr = 0, t_dp = 0, t_nose[2] = {0, 0}, t_right[2] = {0, 0};
  int t_tries = 0;
  uint32_t t_hold = 0;
  // accel
  uint8_t a_asked = 0, a_taken = 0, a_pos = 0;
  uint32_t a_sent = 0, a_seen = 0;
  float a_before[6] = {0}, a_after[6] = {0}, a_before2[6] = {0};   // the board's own calibration (IMU 1, IMU 2), read, never written
  bool a_have2 = false;
  bool a_inside = false;
  // level: [0] nose up, [1] right side down, degrees
  float l_m1[2] = {0, 0}, l_m2[2] = {0, 0}, l_b[2] = {0, 0}, l_t[2] = {0, 0}, l_yaw1 = 0, l_trim0[2] = {0, 0};
  float l_check[2] = {0, 0};
  float l_turn = 0;               // degrees turned between the two measurements, by the gyro
  bool l_accepted = false, l_have_yaw = false;
  uint32_t l_still = 0;
  // sensors
  int s_sub = 0;
  uint8_t s_ok[3] = {0, 0, 0};
  char s_why[3][110];
  bool s_high = false, s_low = false;
  uint16_t s_top = 0;
  FlowFit s_fit;
  uint32_t s_flow_last = 0;
  int f_rn = 0, f_rgood = 0, f_en = 0, f_epos = 0, f_fn = 0, f_false = 0, f_an = 0;
  float f_rsum = 0, f_amin[2] = {0, 0}, f_amax[2] = {0, 0}, f_asum[2] = {0, 0}, f_x[2] = {0, 0}, f_y[2] = {0, 0};
  uint32_t f_last_ekf = 0, f_last_rng = 0, f_last_flow = 0, f_last_att = 0;
  // battery
  float b_lev[4] = {0, 0, 0, 0}, b_mult = 0, b_meter = 0, b_new_mult = 0;
  int b_cells = 0, b_want = 0;
  uint32_t b_pack_ms = 0;
  bool b_ok = false;
  char b_detail[110] = "";
  char pre[6][51];
  int n_pre = 0;
  // motors
  uint8_t m_fn[4] = {33, 34, 35, 36}, m_newfn[4] = {33, 34, 35, 36}, m_newfn_want[4] = {33, 34, 35, 36};
  uint32_t m_rv = 0, m_newrv = 0, m_newrv_want = 0, m_props = 0;
  float m_arm = 0.07f, m_pct = 8.0f, m_bd = 15;
  int m_o = 0, m_k = 0, m_rep = 0;
  uint8_t m_corner[4] = {0, 0, 0, 0}, m_cw[4] = {0, 0, 0, 0};
  bool m_have[4] = {false, false, false, false};
  bool m_after_apply = false;
  uint16_t m_peak_last[4] = {0, 0, 0, 0};
  uint16_t m_chk_rpm[4] = {0, 0, 0, 0};
  uint8_t m_started[4] = {0, 0, 0, 0}, m_tried[4] = {0, 0, 0, 0};
  bool m_no_telem = false;
  bool m_out = false;             // this quad is built props out (FRAME_TYPE 3): every motor turns the other way
  bool bare_seen = false;         // the settings step found the whole no-flow-sensor set on the board
  float m_br = 0, m_bp = 0, m_dr = 0, m_dp = 0;   // the tip: attitude it started from, and the change since (degrees)
  int m_tc = -1, m_tcand = -1;    // the corner tipped toward (held 0.6 s), and the one it is tipped toward now
  uint32_t m_th = 0;
  uint32_t m_level_ms = 0;        // standing level on the table since then (before the idle starts)
  // the spin in progress
  bool sp_on = false, sp_acked = false;
  int sp_test = 0;
  uint32_t sp_ms = 0, sp_len = 0, sp_end = 0, sp_check = 0;
  uint16_t sp_peak[4] = {0, 0, 0, 0};
  uint32_t sp_sum[4] = {0, 0, 0, 0}, sp_cnt[4] = {0, 0, 0, 0};
  bool sp_alarm = false;
  // pre-arm checks
  bool f_guided = false, f_read = false;
  uint32_t f_mode_ms = 0, f_level_ms = 0;
  int f_k = 0;                    // the corner whose motor is checked next (0 front right .. 3 front left)
  uint16_t f_rpm[4] = {0, 0, 0, 0}, f_peak[4] = {0, 0, 0, 0}, f_other[4] = {0, 0, 0, 0};   // per corner, from the ESC
  uint8_t f_spun[4] = {0, 0, 0, 0};
  uint8_t f_it[4] = {0, 0, 0, 0}; // the four checks: motors, battery, the flight controller's own, GUIDED here
  char f_itd[4][110];
  float f_volt = 0;
  int f_cells = 0;
  uint8_t f_back = SU_NONE;       // the step a failure sends the set-up back to
  void finish_checks(uint32_t now);
};

}  // namespace hf

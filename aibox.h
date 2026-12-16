// aibox: the one door between a participant's code and the pilot.
//
// A participant's code (src/user/) never talks to the flight controller. It can only leave
// a wish here: "this velocity, for this long". The pilot looks in here twenty times a
// second and decides, by its own rules, whether any of it is flown. Everything about this
// door is built so that a fault ends in "hold still":
//   - a wish lasts three seconds at most and is forgotten when its time is up;
//   - numbers that are not numbers, or too many wishes, are thrown away;
//   - if the participant's loop stops coming round, the door shuts (mode OFF);
//   - LIVE can only be switched on while the quad is already hovering, and it switches
//     itself off the moment the quad is no longer flying under this companion;
//   - changing the mode empties the queue, so nothing asked for in DRY RUN is ever flown.
// For a script from the page the strict rules are added (set_strict):
//   - LIVE only after this very code has been tried on DRY RUN, with the camera answering,
//     and not while the code is stopped by a mistake;
//   - nothing is flown while the camera's last result is older than 1.5 s;
//   - on LIVE, if the code fails (a mistake, it hangs) or the camera stays silent for 3 s,
//     the door shuts and the quad is landed.
// Plain C++ with no Arduino in it: the same file is tested on a computer (tests/).
// The caller keeps one lock around every call (the sketch's aiLock).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hf {

enum class AiMode : uint8_t { OFF = 0, DRY_RUN = 1, LIVE = 2 };

static const int AI_QUEUE = 12;                  // pieces of motion that can wait in line
static const uint32_t AI_STEP_MAX_MS = 3000;     // one piece lasts at most this long
static const uint32_t AI_STALL_MS = 1200;        // the participant's loop silent this long: door shut
static const uint32_t AI_SLOW_US = 50000;        // a loop slower than this is counted and shown
// the strict rules (code that came from the page: a script nobody compiled or reviewed)
static const uint32_t AI_CAMERA_HOLD_MS = 1500;  // the camera's last result older than this: nothing is flown
static const uint32_t AI_CAMERA_LAND_MS = 3000;  // on LIVE and silent this long: the code is switched off and the quad lands
static const uint32_t AI_TRIAL_MS = 20000;       // this long on DRY RUN counts as tried, even if no move was asked for
// what one piece may ask for at the very most; the pilot's own limits are tighter still
static const float AI_CAP_SPEED = 0.5f, AI_CAP_CLIMB = 0.4f, AI_CAP_YAW_DPS = 60.0f;

struct AiStep {
  float fwd = 0, right = 0, up = 0;   // m/s in the quad's own frame: forward, right, up
  float yaw_dps = 0;                  // degrees a second, clockwise positive
  uint32_t ms = 0;                    // for how long
  char label[10] = {0};               // a word for the phone's page
};

// what a participant's code may know about the quad
struct AiTelemetry {
  bool flying = false;                // in the air and flown by this companion
  float height = 0;                   // m above the floor
  float volt = 0;                     // battery, V
  int cells = 0;
  float yaw = 0;                      // rad
  float max_speed = 0.30f, max_climb = 0.25f, max_yaw_dps = 34.0f;   // the pilot's limits now
};

// one picture's result from the camera board, in the picture's pixels
struct VisDet {
  uint8_t cls = 0, score = 0;         // class number of the model, score 0 to 100
  bool has_box = false;               // false: a classification result, the whole picture
  float cx = 0, cy = 0, w = 0, h = 0;
};
struct VisPoint { float x = 0, y = 0; uint8_t score = 0; };
struct VisPose {
  VisDet box;
  int n = 0;
  VisPoint pt[17];
};
struct VisFrame {
  bool connected = false;
  uint32_t seq = 0, t_ms = 0;
  float fps = 0;
  int w = 0, h = 0;
  int n_det = 0;
  VisDet det[16];
  int n_pose = 0;
  VisPose pose[2];
};

// A camera mounted upside down: one picture's result turned half round about the picture's middle,
// boxes and the points of a pose alike, so that right is right and up is up again. w and h are the
// picture's size for a result that did not say its own. A classification has no place and is left alone.
void frame_turn(VisFrame *f, int w, int h);

class AiBox {
 public:
  // ---- the phone
  // 0 if taken, else a short reason why not. `flying`: the pilot is in its FLYING state.
  const char *set_mode(AiMode m, bool flying, uint32_t now);
  AiMode mode() const { return mode_; }
  // shut the door and forget everything asked for; `why` is shown on the page
  void off(const char *why, uint32_t now);

  // ---- the strict rules, for code that came from the page
  void set_strict(bool on, uint32_t now);        // on: for this (new) code; its trial on DRY RUN starts afresh
  bool strict() const { return strict_; }
  bool tried() const { return tried_; }          // this code has been tried on DRY RUN
  // The code cannot go on (a mistake, it hangs, the camera is gone). The door shuts; if the
  // code was flying the quad under the strict rules, the quad is landed (take_land()).
  void fail(const char *why, uint32_t now);
  void halt(const char *why);                    // the code is stopped by a mistake: no DRY RUN, no LIVE until new code comes
  void resume() { halted_[0] = 0; }
  // why nothing the code asks for would be flown right now, whatever the pilot thinks; 0: no such reason
  const char *held(uint32_t now) const;

  // ---- the participant's task
  void replace(const AiStep *steps, int n, uint32_t now);
  void clear();
  bool busy(uint32_t now);
  void beat(uint32_t now, uint32_t loop_us);    // after every turn of the participant's loop
  uint32_t loop_us() const { return loop_us_; }          // how long the last turn took, and the longest so far
  uint32_t loop_max_us() const { return loop_max_us_; }
  void ask_land();
  void set_name(const char *s);
  void set_status(const char *s);
  void set_labels(const char *const *labels, int n);   // names the code gives the classes; none (n = 0): the model's own
  // The names in force: the code's if it gave any (labels(...)), else the ones the model on the
  // camera board carries itself (set_model).
  int label_id(const char *name) const;           // the class number that goes by this name, or -1
  const char *label_name(int id) const;           // "" if it has none
  int label_count() const { return n_labels_ > 0 ? n_labels_ : n_mlabels_; }
  void log(const char *s, uint32_t now);
  void started(uint32_t now);                    // the participant's set-up function came back
  void disable(const char *why);                 // the participant's code is not run at all this time
  bool is_disabled() const { return disabled_[0] != 0; }

  // ---- the camera task
  // what the model on the camera board says of itself (its name, its class names in its own order)
  void set_model(const char *name, const char *const *classes, int n);
  const char *model_name() const { return model_name_; }
  void vision(const VisFrame &f, uint32_t now);  // a picture's result (seq and fps are worked out here)
  void vision_down(uint32_t now);                // the camera board is not answering
  void vision_get(VisFrame *out) const { *out = vis_; }
  void set_frame_fallback(int w, int h);         // the picture's size, until the camera says it

  // ---- the pilot's loop
  void telemetry(const AiTelemetry &t) { tel_ = t; }
  AiTelemetry telemetry() const { return tel_; }
  // What is wished for right now. false: nothing, hold still. It moves on through the
  // queue as time passes; call it as often as you like.
  bool current(uint32_t now, AiStep *out);
  bool take_land();                              // true once after ask_land() in LIVE, and once after a failure that lands
  const char *land_why() const { return land_why_; }   // what to tell the pilot's page about that landing
  // Call every loop. Shuts the door if the participant's loop has stopped coming round,
  // or if LIVE is on and the quad is not flying any more.
  void watch(uint32_t now);
  bool running(uint32_t now) const;              // the participant's loop is coming round

  // ---- the phone's page: one JSON object, at most `max` bytes; 0 if it does not fit
  int json(char *out, int max, uint32_t now) const;
  // one plain line for the USB serial monitor: the code, what it says and asks, the camera
  int line(char *out, int max, uint32_t now) const;

  // for tests
  int queued() const { return count_; }
  uint32_t dropped() const { return dropped_; }

 private:
  void advance(uint32_t now);
  static void clean(char *dst, size_t max, const char *src);

  AiMode mode_ = AiMode::OFF;
  AiStep q_[AI_QUEUE];
  int head_ = 0, count_ = 0;
  uint32_t step_ms_ = 0;                // when the piece at the head began
  bool want_land_ = false;
  bool fail_land_ = false;              // a failure on LIVE under the strict rules: land
  char land_why_[64] = "your code asked to land";
  bool strict_ = false, tried_ = false;
  uint32_t trial_since_ = 0;            // on DRY RUN since then (0: not on DRY RUN)
  char moves_[48] = {0};                // the moves asked for on DRY RUN so far, by their labels: "left,right"
  char halted_[72] = {0};               // why the code is stopped (empty: it is not)
  uint32_t dropped_ = 0;                // wishes thrown away for bad numbers

  bool started_ = false;
  uint32_t beat_ms_ = 0, loop_us_ = 0, loop_max_us_ = 0, slow_ = 0;
  char disabled_[72] = {0};

  char name_[32] = {0};
  char status_[64] = {0};
  char why_[64] = {0};                  // why the door was last shut, or a mode was refused
  uint32_t why_ms_ = 0;
  char labels_[32][16];
  int n_labels_ = 0;
  char model_name_[48] = {0};           // the model on the camera board, by its own account
  char mlabels_[32][16];                // ... and its class names
  int n_mlabels_ = 0;
  struct Line { char text[72]; uint32_t ms; };
  Line logs_[8];
  int log_next_ = 0, log_n_ = 0;

  AiTelemetry tel_;
  VisFrame vis_;
  uint32_t vis_prev_ms_ = 0;
  int fb_w_ = 240, fb_h_ = 240;
};

}  // namespace hf

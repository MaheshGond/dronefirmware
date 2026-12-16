// A participant's MicroPython script inside the companion: where it comes from (the page),
// how it is run (about ten times a second, in the participant's own task), and what it may
// do: leave a wish in the aibox, like any participant code. The pilot decides.
//
// Its vocabulary has no flips and no tricks, only gentle moves, stop and land, and nothing it
// asks for can leave the pilot's limits (speed, height band, leash).
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "aibox.h"

namespace hf {

class PyHost {
 public:
  static const int SRC_MAX = 3500;          // characters of script
  static const uint32_t STUCK_MS = 400;     // a turn of the script longer than this is stopped from outside
  static const int STEADY_MS = 300;         // sees(): in sight this long without a break (detections flicker)

  // ---- any task
  bool offer(const char *src);              // a script from the page; taken up at the next turn. false: too long
  // The page's Run button. Code is taken only while the quad is on the ground: nobody writes
  // code under a flying quad. Returns 0 if taken, else the reason. (Should the switch stand on
  // LIVE all the same, it drops to OFF.) Call it holding the aibox's lock.
  const char *submit(AiBox &box, const char *src, uint32_t now, bool on_ground);
  // A script that is kept (the page shows it) but not started, with the reason: the one that
  // crashed the companion last time. The next Run takes its place.
  void hold(const char *src, const char *why);
  void copy_source(char *out, int room) const;   // the newest script: the one waiting, else the one in force
  bool python_next() const { return waiting_ || (has_ && !held_[0]); }   // the next turn runs Python
  void watch(uint32_t now);                 // stops a script that does not come back (the flying loop calls it)
  int state() const;                        // 0 none, 1 running, 2 stopped by an error
  bool active() const { return has_; }      // a script is in force (running, or stopped by its error)
  const char *source() const { return src_; }
  const char *error() const;
  int error_line() const;
  int json(char *out, int max) const;       // {"state":1,"line":0,"err":"...","n":123}

  // ---- the participant's task only
  void begin(void *heap, size_t heap_size, void *stack_top, size_t stack_room);
  void stack(void *stack_top, size_t stack_room) { stack_top_ = stack_top; stack_room_ = stack_room; }   // if the caller's frame moves (tests)
  // One turn: loads a waiting script, runs the one in force. `lock` and `unlock` go round every
  // use of the aibox. Returns true if a script is in force (the C++ behaviour is then not run).
  bool turn(AiBox &box, uint32_t now, void (*lock)(), void (*unlock)());

  // ---- what the script's words do (called back from inside the interpreter)
  int sees(const char *label, int min_score, int hold_ms);
  int find(const char *label, float *xyss, char *name, int name_room);
  void move(float fwd, float right, float up, float turn_dps, int ms, const char *what);
  void stop();
  void land();
  void say(const char *text);
  void print(const char *text);
  void labels(int n, const char *const *names);
  float number(int which);
  uint32_t now() const { return now_; }

 private:
  int class_of(const char *label);
  void stopped(AiBox &box);
  const VisDet *best_of(int cls, int min_score) const;

  char src_[SRC_MAX + 1] = {0};             // the script in force
  char next_[SRC_MAX + 1] = {0};            // a script waiting to be taken up
  volatile bool waiting_ = false;
  bool has_ = false;
  bool begun_ = false;
  void *stack_top_ = nullptr;
  size_t stack_room_ = 0;

  AiBox *box_ = nullptr;
  void (*lock_)() = nullptr;
  void (*unlock_)() = nullptr;
  uint32_t now_ = 0;
  volatile uint32_t busy_since_ = 0;        // a turn of the script began then (0: none running)

  VisFrame frame_;                          // what the camera saw, as it stood when this turn began
  bool fresh_ = false;
  uint32_t since_[32] = {0};                // since when each class has been in sight without a break
  uint32_t print_ms_ = 0;
  int prints_ = 0;
  bool told_unknown_ = false;
  char held_[120] = {0};                    // why the script in src_ was not started (empty: it was)
  bool held_told_ = false;
};

PyHost &py_host();

}  // namespace hf

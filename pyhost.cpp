#include "pyhost.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <pyrun.h>

namespace hf {

PyHost &py_host() {
  static PyHost one;
  return one;
}

namespace {
struct Hold {                                // the aibox's lock, for as long as this lives
  void (*unlock)();
  Hold(void (*lock)(), void (*u)()) : unlock(u) { if (lock) lock(); }
  ~Hold() { if (unlock) unlock(); }
};

int h_sees(void *c, const char *l, int m, int h) { return ((PyHost *)c)->sees(l, m, h); }
int h_find(void *c, const char *l, float *v, char *n, int r) { return ((PyHost *)c)->find(l, v, n, r); }
void h_move(void *c, float f, float r, float u, float t, int ms, const char *w) { ((PyHost *)c)->move(f, r, u, t, ms, w); }
void h_stop(void *c) { ((PyHost *)c)->stop(); }
void h_land(void *c) { ((PyHost *)c)->land(); }
void h_say(void *c, const char *t) { ((PyHost *)c)->say(t); }
void h_print(void *c, const char *t) { ((PyHost *)c)->print(t); }
void h_labels(void *c, int n, const char *const *names) { ((PyHost *)c)->labels(n, names); }
float h_number(void *c, int w) { return ((PyHost *)c)->number(w); }
uint32_t h_now(void *c) { return ((PyHost *)c)->now(); }
}  // namespace

// ---------------------------------------------------------------- any task
bool PyHost::offer(const char *src) {
  if (!src || strlen(src) > (size_t)SRC_MAX) return false;
  strcpy(next_, src);
  waiting_ = true;
  return true;
}

const char *PyHost::submit(AiBox &box, const char *src, uint32_t now, bool on_ground) {
  if (!on_ground) return "the quad is in the air: land it first, then send your code";
  if (!offer(src)) return "too long: 3500 characters at most";
  if (box.mode() == AiMode::LIVE) box.off("new code: try it on DRY RUN first", now);
  return 0;
}

void PyHost::hold(const char *src, const char *why) {
  snprintf(src_, sizeof(src_), "%s", src ? src : "");
  snprintf(held_, sizeof(held_), "%s", (why && why[0]) ? why : "not started");
  held_told_ = false;
  waiting_ = false;
  has_ = true;
}

void PyHost::copy_source(char *out, int room) const {
  if (room > 0) snprintf(out, (size_t)room, "%s", waiting_ ? next_ : src_);
}

void PyHost::watch(uint32_t now) {
  uint32_t since = busy_since_;
  if (since && (int32_t)(now - since) > (int32_t)STUCK_MS) pyrun_abort();
}

int PyHost::state() const { return !has_ ? 0 : (held_[0] ? 2 : pyrun_state()); }
const char *PyHost::error() const { return !has_ ? "" : (held_[0] ? held_ : pyrun_error()); }
int PyHost::error_line() const { return (has_ && !held_[0]) ? pyrun_error_line() : 0; }

int PyHost::json(char *out, int max) const {
  char e[240];
  size_t k = 0;
  for (const char *p = error(); *p && k + 2 < sizeof(e); p++) {      // clean text: no quotes, no control characters
    char c = *p;
    if (c == '"') c = '\'';
    if (c == '\\') c = '/';
    if ((unsigned char)c < 32) c = ' ';
    e[k++] = c;
  }
  e[k] = 0;
  int n = snprintf(out, (size_t)max, "{\"state\":%d,\"line\":%d,\"err\":\"%s\",\"n\":%d}", state(), error_line(), e, (int)strlen(src_));
  return (n > 0 && n < max) ? n : 0;
}

// ---------------------------------------------------------------- the participant's task
void PyHost::begin(void *heap, size_t heap_size, void *stack_top, size_t stack_room) {
  pyrun_init(heap, heap_size);
  stack_top_ = stack_top;
  stack_room_ = stack_room;
  begun_ = true;
}

bool PyHost::turn(AiBox &box, uint32_t now, void (*lock)(), void (*unlock)()) {
  static const pyrun_host_t host = {nullptr, h_sees, h_find, h_move, h_stop, h_land, h_say, h_print, h_labels, h_number, h_now};
  if (!begun_) return false;
  box_ = &box;
  lock_ = lock;
  unlock_ = unlock;
  now_ = now ? now : 1;

  // what the camera sees, once for the whole turn; and since when each class has been in sight
  {
    Hold h(lock_, unlock_);
    box.vision_get(&frame_);
  }
  fresh_ = frame_.connected && (int32_t)(now_ - frame_.t_ms) < 1500;
  for (int c = 0; c < 32; c++) {
    if (best_of(c, 60)) { if (!since_[c]) since_[c] = now_; }
    else since_[c] = 0;
  }

  if (waiting_) {                            // a new script from the page
    {
      Hold h(lock_, unlock_);
      strcpy(src_, next_);
      waiting_ = false;
    }
    bool blank = true;
    for (const char *p = src_; *p; p++) if (*p != ' ' && *p != '\n' && *p != '\r' && *p != '\t') blank = false;
    told_unknown_ = false;
    held_[0] = 0;
    if (blank) {                             // an empty script: none in force, the C++ behaviour runs again
      pyrun_unload();
      has_ = false;
      Hold h(lock_, unlock_);
      box.clear();
      box.resume();
      box.set_strict(false, now_);
      box.set_labels(nullptr, 0);             // the names are the model's own again
      box.log("Python code removed", now_);
      return false;
    }
    has_ = true;
    pyrun_host_t mine = host;
    mine.ctx = this;
    static pyrun_host_t kept;                // the interpreter keeps a pointer to it
    kept = mine;
    {
      Hold h(lock_, unlock_);
      box.clear();
      box.resume();
      box.set_strict(true, now_);            // code from the page: the strict rules, and its trial on DRY RUN starts afresh
      box.set_labels(nullptr, 0);            // names an earlier script gave are gone: the model's own, until this one calls labels(...)
      box.set_name("Python code");
      box.set_status("");
    }
    busy_since_ = now_;
    int ok = pyrun_load(src_, &kept, stack_top_, stack_room_);
    busy_since_ = 0;
    Hold h(lock_, unlock_);
    if (ok) box.log("your Python code is running", now_);
    else stopped(box);
    return true;
  }

  if (!has_) return false;
  if (held_[0]) {                            // kept but not started (it crashed the companion last time)
    if (!held_told_) {
      held_told_ = true;
      Hold h(lock_, unlock_);
      box.set_strict(true, now_);
      box.fail("your code is not started", now_);
      box.halt(held_);
      box.set_name("Python code");
      box.set_status("stopped by an error");
      box.log(held_, now_);
    }
    return true;
  }
  if (pyrun_state() == PYRUN_RUNNING) {
    busy_since_ = now_;
    pyrun_set_stack(stack_top_, stack_room_);
    int ok = pyrun_tick();
    busy_since_ = 0;
    if (!ok) {
      Hold h(lock_, unlock_);
      stopped(box);
    }
  }
  return true;
}

// The script has stopped by a mistake (the caller holds the lock): the door shuts, and if the
// script was flying the quad, the quad is landed. Nothing more is taken from it until new code comes.
void PyHost::stopped(AiBox &box) {
  box.fail("your code stopped by a mistake", now_);
  box.halt(pyrun_error());
  box.set_status("stopped by an error");
  box.log(pyrun_error(), now_);
}

// ---------------------------------------------------------------- the script's words
const VisDet *PyHost::best_of(int cls, int min_score) const {
  if (!fresh_) return nullptr;
  const VisDet *best = nullptr;
  for (int i = 0; i < frame_.n_det && i < 16; i++) {
    const VisDet &d = frame_.det[i];
    if ((cls < 0 || d.cls == cls) && d.score >= min_score && (!best || d.score > best->score)) best = &d;
  }
  return best;
}

int PyHost::class_of(const char *label) {
  if (!label || !label[0]) return -1;
  if (label[0] == '#') return atoi(label + 1);                       // a class number
  int id;
  {
    Hold h(lock_, unlock_);
    id = box_->label_id(label);
  }
  if (id < 0 && !told_unknown_) {                                    // said once: a word the model does not have
    told_unknown_ = true;
    char line[72], have[40] = "";
    Hold h(lock_, unlock_);
    size_t o = 0;
    for (int i = 0; i < box_->label_count() && o + 3 < sizeof(have); i++)
      o += (size_t)snprintf(have + o, sizeof(have) - o, "%s%.14s", i ? ", " : "", box_->label_name(i));
    if (o >= sizeof(have)) have[sizeof(have) - 1] = 0;
    if (have[0]) snprintf(line, sizeof(line), "no class is called '%.14s'. There is: %s", label, have);
    else snprintf(line, sizeof(line), "no class is called '%.14s': the model gave no names, use labels(...)", label);
    box_->log(line, now_);
  }
  return id < 0 ? -2 : id;
}

int PyHost::sees(const char *label, int min_score, int hold_ms) {
  int cls = class_of(label);
  if (cls == -2 || cls > 31) return 0;
  if (min_score < 1) min_score = 1;
  if (!best_of(cls, min_score)) return 0;
  if (cls < 0) return 1;
  if (hold_ms < STEADY_MS) hold_ms = STEADY_MS;          // one picture is not a sighting: detections flicker
  return since_[cls] && (int32_t)(now_ - since_[cls]) >= hold_ms;
}

int PyHost::find(const char *label, float *v, char *name, int room) {
  int cls = (label && label[0]) ? class_of(label) : -1;
  if (cls == -2) return 0;
  const VisDet *d = best_of(cls, 1);
  if (!d) return 0;
  float W = frame_.w > 0 ? (float)frame_.w : 240.0f, Hh = frame_.h > 0 ? (float)frame_.h : 240.0f;
  if (d->has_box) {
    v[0] = d->cx / (W / 2) - 1.0f;
    v[1] = d->cy / (Hh / 2) - 1.0f;
    v[2] = (d->w * d->h) / (W * Hh);
  } else {                                   // a classification: the whole picture
    v[0] = 0;
    v[1] = 0;
    v[2] = 1;
  }
  v[3] = d->score;
  if (name && room > 0) {
    Hold h(lock_, unlock_);
    const char *n = box_->label_name(d->cls);
    if (n[0]) snprintf(name, (size_t)room, "%s", n);
    else snprintf(name, (size_t)room, "class %d", d->cls);
  }
  return 1;
}

void PyHost::move(float fwd, float right, float up, float turn_dps, int ms, const char *what) {
  AiStep s;
  s.fwd = fwd;
  s.right = right;
  s.up = up;
  s.yaw_dps = turn_dps;
  s.ms = (uint32_t)(ms < 0 ? 0 : ms);
  snprintf(s.label, sizeof(s.label), "%s", what ? what : "");
  Hold h(lock_, unlock_);
  box_->replace(&s, 1, now_);
}

void PyHost::stop() {
  Hold h(lock_, unlock_);
  box_->clear();
}

void PyHost::land() {
  Hold h(lock_, unlock_);
  box_->ask_land();
}

void PyHost::say(const char *text) {
  Hold h(lock_, unlock_);
  box_->set_status(text);
}

void PyHost::print(const char *text) {      // five lines a second at most: the list holds eight
  if ((int32_t)(now_ - print_ms_) >= 1000) { print_ms_ = now_; prints_ = 0; }
  if (prints_++ >= 5) return;
  Hold h(lock_, unlock_);
  box_->log(text, now_);
}

void PyHost::labels(int n, const char *const *names) {
  Hold h(lock_, unlock_);
  box_->set_labels(names, n);
}

float PyHost::number(int which) {
  AiTelemetry t;
  {
    Hold h(lock_, unlock_);
    t = box_->telemetry();
  }
  switch (which) {
    case 0: return t.height;
    case 1: return t.volt;
    case 2: return t.flying ? 1.0f : 0.0f;
    case 3: return fresh_ ? (float)frame_.n_det : 0.0f;
    default: return 0;
  }
}

}  // namespace hf

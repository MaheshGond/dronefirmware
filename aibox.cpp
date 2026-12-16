#include "aibox.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace hf {

static float capf(float v, float lim) { return v < -lim ? -lim : (v > lim ? lim : v); }

// Milliseconds from t to now. The participant's task, the phone's task and the flying loop each
// read the clock for themselves, so a time stored by one can be a millisecond or two NEWER than
// the "now" another one brings (seen on the XIAO, 1 December 2026: the door shut by itself
// within a second, because 100 - 101 as an unsigned number is four thousand million). A time
// from the future counts as "just now".
static uint32_t since(uint32_t now, uint32_t t) {
  int32_t d = (int32_t)(now - t);
  return d < 0 ? 0u : (uint32_t)d;
}

// Text from a participant's code goes into a web page: keep it to plain printable
// characters and out of JSON's way.
void AiBox::clean(char *dst, size_t max, const char *src) {
  size_t n = 0;
  for (; src && src[n] && n + 1 < max; n++) {
    char c = src[n];
    dst[n] = (c == '"' || c == '\\' || c < 32 || c > 126) ? ' ' : c;
  }
  if (max) dst[n] = 0;
}

void AiBox::clear() {
  head_ = 0;
  count_ = 0;
  step_ms_ = 0;
}

void AiBox::off(const char *why, uint32_t now) {
  mode_ = AiMode::OFF;
  clear();
  want_land_ = false;
  trial_since_ = 0;
  clean(why_, sizeof(why_), why ? why : "");
  why_ms_ = now ? now : 1;
}

bool AiBox::running(uint32_t now) const {
  return started_ && !disabled_[0] && beat_ms_ != 0 && since(now, beat_ms_) <= AI_STALL_MS;
}

const char *AiBox::set_mode(AiMode m, bool flying, uint32_t now) {
  const char *no = 0;
  if (m == AiMode::OFF) {
    off("switched off", now);
    return 0;
  }
  if (m != AiMode::DRY_RUN && m != AiMode::LIVE) no = "no such mode";
  else if (disabled_[0]) no = "your code is switched off (see the page)";
  else if (!running(now)) no = "your code is not running";
  else if (halted_[0]) no = "your code stopped by a mistake: correct it and Run again";
  else if (m == AiMode::LIVE && !flying) no = "take off first: LIVE is for a quad that is hovering";
  else if (m == AiMode::LIVE && strict_ && !tried_) no = "try this code on DRY RUN first";
  else if (m == AiMode::LIVE && strict_ && held(now)) no = "the camera is not answering: no LIVE without it";
  if (no) {
    clean(why_, sizeof(why_), no);
    why_ms_ = now ? now : 1;
    return no;
  }
  if (m != mode_) clear();            // nothing asked for in another mode is carried over
  if (m == AiMode::DRY_RUN && mode_ != AiMode::DRY_RUN) trial_since_ = now ? now : 1;
  if (m != AiMode::DRY_RUN) trial_since_ = 0;
  mode_ = m;
  want_land_ = false;
  why_[0] = 0;
  return 0;
}

// ---- the strict rules ---------------------------------------------------------------------
void AiBox::set_strict(bool on, uint32_t now) {
  strict_ = on;
  tried_ = false;
  moves_[0] = 0;
  trial_since_ = (on && mode_ == AiMode::DRY_RUN) ? (now ? now : 1) : 0;   // new code: its trial starts afresh
  if (mode_ == AiMode::LIVE) off("new code: try it on DRY RUN first", now);
}

void AiBox::halt(const char *why) { clean(halted_, sizeof(halted_), (why && why[0]) ? why : "stopped"); }

const char *AiBox::held(uint32_t now) const {
  if (!strict_) return 0;
  if (!vis_.connected || vis_.t_ms == 0 || since(now, vis_.t_ms) > AI_CAMERA_HOLD_MS) return "the camera is not answering";
  return 0;
}

void AiBox::fail(const char *why, uint32_t now) {
  bool land = strict_ && mode_ == AiMode::LIVE && tel_.flying;
  char text[64];
  snprintf(text, sizeof(text), "%s: %s", (why && why[0]) ? why : "your code stopped", land ? "landing" : "switched off");
  off(text, now);
  if (land) {
    fail_land_ = true;
    clean(land_why_, sizeof(land_why_), text);
    log(text, now);
  }
}

void AiBox::replace(const AiStep *steps, int n, uint32_t now) {
  if (mode_ == AiMode::OFF || disabled_[0]) {         // OFF: wishes are not even kept
    clear();
    return;
  }
  if (!steps || n <= 0) {
    clear();
    return;
  }
  if (n > AI_QUEUE) n = AI_QUEUE;
  for (int i = 0; i < n; i++) {
    const AiStep &s = steps[i];
    if (!isfinite(s.fwd) || !isfinite(s.right) || !isfinite(s.up) || !isfinite(s.yaw_dps)) {
      dropped_++;                                     // not a number: the whole wish is thrown away
      clear();
      return;
    }
  }
  for (int i = 0; i < n; i++) {
    AiStep &d = q_[i];
    d = steps[i];
    d.fwd = capf(d.fwd, AI_CAP_SPEED);
    d.right = capf(d.right, AI_CAP_SPEED);
    d.up = capf(d.up, AI_CAP_CLIMB);
    d.yaw_dps = capf(d.yaw_dps, AI_CAP_YAW_DPS);
    if (d.ms > AI_STEP_MAX_MS) d.ms = AI_STEP_MAX_MS;
    d.label[sizeof(d.label) - 1] = 0;
    char lab[sizeof(d.label)];
    clean(lab, sizeof(lab), d.label);
    memcpy(d.label, lab, sizeof(lab));
  }
  head_ = 0;
  count_ = n;
  step_ms_ = now ? now : 1;
  if (strict_ && mode_ == AiMode::DRY_RUN) {          // the trial: a move was asked for while someone watched
    for (int i = 0; i < n; i++) {
      const AiStep &s = q_[i];
      if (s.fwd == 0 && s.right == 0 && s.up == 0 && s.yaw_dps == 0) continue;
      tried_ = true;
      const char *lab = s.label[0] ? s.label : "move";
      size_t len = strlen(lab), have = strlen(moves_);
      bool known = false;
      for (const char *p = moves_; (p = strstr(p, lab)) != 0; p += len)
        if ((p == moves_ || p[-1] == ',') && (p[len] == 0 || p[len] == ',')) { known = true; break; }
      if (!known && have + len + 2 < sizeof(moves_)) {
        if (have) moves_[have++] = ',';
        memcpy(moves_ + have, lab, len + 1);
      }
    }
  }
}

void AiBox::advance(uint32_t now) {
  while (count_ > 0 && since(now, step_ms_) >= q_[head_].ms) {
    step_ms_ += q_[head_].ms;
    head_++;
    count_--;
  }
  if (count_ == 0) head_ = 0;
}

bool AiBox::current(uint32_t now, AiStep *out) {
  if (mode_ == AiMode::OFF) return false;
  advance(now);
  if (count_ <= 0) return false;
  if (mode_ == AiMode::LIVE && held(now)) return false;       // strict: no fresh camera result, nothing is flown
  if (out) *out = q_[head_];
  return true;
}

bool AiBox::busy(uint32_t now) {
  if (mode_ == AiMode::OFF) return false;
  advance(now);
  return count_ > 0;
}

void AiBox::beat(uint32_t now, uint32_t loop_us) {
  beat_ms_ = now ? now : 1;
  loop_us_ = loop_us;
  if (loop_us > loop_max_us_) loop_max_us_ = loop_us;
  if (loop_us > AI_SLOW_US) slow_++;
}

void AiBox::ask_land() {
  if (mode_ == AiMode::LIVE) want_land_ = true;
}

bool AiBox::take_land() {
  if (fail_land_) {                                   // the code failed while it flew the quad: the door is shut already
    fail_land_ = false;
    want_land_ = false;
    return true;
  }
  if (!want_land_ || mode_ != AiMode::LIVE) {
    want_land_ = false;
    return false;
  }
  want_land_ = false;
  clean(land_why_, sizeof(land_why_), "your code asked to land");
  return true;
}

void AiBox::started(uint32_t now) {
  started_ = true;
  beat_ms_ = now ? now : 1;
}

void AiBox::disable(const char *why) {
  clean(disabled_, sizeof(disabled_), why && why[0] ? why : "switched off");
  mode_ = AiMode::OFF;
  clear();
  want_land_ = false;
  trial_since_ = 0;
}

void AiBox::watch(uint32_t now) {
  if (mode_ == AiMode::OFF) return;
  if (!running(now)) {
    fail("your code stopped answering", now);         // "...: switched off", or under the strict rules on LIVE "...: landing"
    return;
  }
  if (mode_ == AiMode::LIVE && !tel_.flying) {
    off("not flying any more: LIVE switched off", now);
    return;
  }
  if (strict_ && mode_ == AiMode::DRY_RUN && trial_since_ && since(now, trial_since_) >= AI_TRIAL_MS) tried_ = true;
  if (strict_ && mode_ == AiMode::LIVE &&
      (!vis_.connected || vis_.t_ms == 0 || since(now, vis_.t_ms) > AI_CAMERA_LAND_MS))
    fail("the camera stopped answering", now);
}

void AiBox::set_name(const char *s) { clean(name_, sizeof(name_), s); }
void AiBox::set_status(const char *s) { clean(status_, sizeof(status_), s); }

void AiBox::set_labels(const char *const *labels, int n) {
  n_labels_ = 0;
  for (int i = 0; i < n && i < 32; i++) {
    clean(labels_[i], sizeof(labels_[i]), labels[i] ? labels[i] : "");
    n_labels_++;
  }
}

void AiBox::set_model(const char *name, const char *const *classes, int n) {
  clean(model_name_, sizeof(model_name_), name ? name : "");
  n_mlabels_ = 0;
  for (int i = 0; i < n && i < 32; i++) {
    clean(mlabels_[i], sizeof(mlabels_[i]), (classes && classes[i]) ? classes[i] : "");
    n_mlabels_++;
  }
}

int AiBox::label_id(const char *name) const {
  if (!name || !name[0]) return -1;
  int count = label_count();
  for (int i = 0; i < count; i++) {
    const char *a = label_name(i), *b = name;     // the same word, capitals or not
    while (*a && *b && ((*a | 32) == (*b | 32) || *a == *b)) { a++; b++; }
    if (!*a && !*b) return i;
  }
  return -1;
}

const char *AiBox::label_name(int id) const {
  if (n_labels_ > 0) return (id >= 0 && id < n_labels_) ? labels_[id] : "";
  return (id >= 0 && id < n_mlabels_) ? mlabels_[id] : "";
}

void AiBox::log(const char *s, uint32_t now) {
  Line &l = logs_[log_next_];
  clean(l.text, sizeof(l.text), s);
  l.ms = now ? now : 1;
  log_next_ = (log_next_ + 1) % 8;
  if (log_n_ < 8) log_n_++;
}

void AiBox::set_frame_fallback(int w, int h) {
  if (w > 0 && w < 10000) fb_w_ = w;
  if (h > 0 && h < 10000) fb_h_ = h;
}

void AiBox::vision(const VisFrame &f, uint32_t now) {
  uint32_t seq = vis_.seq + 1;
  float fps = vis_.fps;
  if (vis_prev_ms_ && now > vis_prev_ms_) {
    float inst = 1000.0f / (float)(now - vis_prev_ms_);
    fps = fps > 0 ? fps * 0.8f + inst * 0.2f : inst;
  }
  vis_prev_ms_ = now;
  vis_ = f;
  vis_.connected = true;
  vis_.seq = seq ? seq : 1;
  vis_.t_ms = now ? now : 1;
  vis_.fps = fps;
  if (vis_.w <= 0) vis_.w = fb_w_;
  if (vis_.h <= 0) vis_.h = fb_h_;
  if (vis_.n_det < 0) vis_.n_det = 0;
  if (vis_.n_det > 16) vis_.n_det = 16;
  if (vis_.n_pose < 0) vis_.n_pose = 0;
  if (vis_.n_pose > 2) vis_.n_pose = 2;
}

void frame_turn(VisFrame *f, int w, int h) {
  float W = (float)(f->w > 0 ? f->w : w), H = (float)(f->h > 0 ? f->h : h);
  for (int i = 0; i < f->n_det; i++)
    if (f->det[i].has_box) {
      f->det[i].cx = W - f->det[i].cx;
      f->det[i].cy = H - f->det[i].cy;
    }
  for (int i = 0; i < f->n_pose; i++) {
    VisPose &p = f->pose[i];
    p.box.cx = W - p.box.cx;
    p.box.cy = H - p.box.cy;
    for (int k = 0; k < p.n && k < 17; k++) {
      p.pt[k].x = W - p.pt[k].x;
      p.pt[k].y = H - p.pt[k].y;
    }
  }
}

void AiBox::vision_down(uint32_t now) {
  (void)now;
  vis_.connected = false;
  vis_.fps = 0;
  vis_.n_det = 0;
  vis_.n_pose = 0;
  vis_prev_ms_ = 0;
}

int AiBox::line(char *out, int max, uint32_t now) const {
  AiStep want;
  bool has = false;
  if (mode_ != AiMode::OFF && count_ > 0) {
    int h = head_, c = count_;
    uint32_t t = step_ms_;
    while (c > 0 && since(now, t) >= q_[h].ms) { t += q_[h].ms; h++; c--; }
    if (c > 0) { want = q_[h]; has = true; }
  }
  int best = -1;                           // the strongest thing the camera reports
  for (int i = 0; i < vis_.n_det; i++)
    if (best < 0 || vis_.det[i].score > vis_.det[best].score) best = i;
  char seen[48] = "nothing";
  if (best >= 0) {
    const VisDet &d = vis_.det[best];
    const char *name = label_name(d.cls)[0] ? label_name(d.cls) : 0;
    if (name) snprintf(seen, sizeof(seen), "%s %d%%%s", name, d.score, d.has_box ? "" : " (class)");
    else snprintf(seen, sizeof(seen), "class %d %d%%%s", d.cls, d.score, d.has_box ? "" : " (class)");
  }
  char asks[72] = "asks for nothing";
  if (has) snprintf(asks, sizeof(asks), "asks fwd %.2f right %.2f up %.2f turn %.0f (%s)",
                    want.fwd, want.right, want.up, want.yaw_dps, want.label);
  int n = snprintf(out, (size_t)max, "your code \"%s\": %s, says \"%s\", %s; camera %s, %.1f a second, %d seen, strongest: %s, %d pose(s)",
                   name_, disabled_[0] ? "SWITCHED OFF" : (running(now) ? "running" : "NOT running"), status_, asks,
                   vis_.connected ? "answering" : "silent", vis_.fps, vis_.n_det, seen, vis_.n_pose);
  return (n < 0 || n >= max) ? 0 : n;
}

int AiBox::json(char *out, int max, uint32_t now) const {
  // what is wished for now, without moving the queue on (this is a const look)
  AiStep want;
  bool has = false;
  if (mode_ != AiMode::OFF && count_ > 0) {
    int h = head_, c = count_;
    uint32_t t = step_ms_;
    while (c > 0 && since(now, t) >= q_[h].ms) { t += q_[h].ms; h++; c--; }
    if (c > 0) { want = q_[h]; has = true; }
  }
  int n = snprintf(out, (size_t)max,
    "{\"mode\":%d,\"run\":%d,\"off\":\"%s\",\"name\":\"%s\",\"status\":\"%s\","
    "\"want\":[%.2f,%.2f,%.2f,%.0f],\"has\":%d,\"label\":\"%s\",\"queue\":%d,"
    "\"loopus\":%lu,\"loopmax\":%lu,\"slow\":%lu,\"dropped\":%lu,\"why\":\"%s\",\"whyage\":%ld,"
    "\"strict\":%d,\"tried\":%d,\"trial\":%ld,\"moves\":\"%s\",\"held\":\"%s\",\"halted\":\"%s\","
    "\"vis\":{\"ok\":%d,\"fps\":%.1f,\"n\":%d,\"poses\":%d},\"labels\":[",
    (int)mode_, running(now) ? 1 : 0, disabled_, name_, status_,
    has ? want.fwd : 0.0f, has ? want.right : 0.0f, has ? want.up : 0.0f, has ? want.yaw_dps : 0.0f,
    has ? 1 : 0, has ? want.label : "", count_,
    (unsigned long)loop_us_, (unsigned long)loop_max_us_, (unsigned long)slow_, (unsigned long)dropped_,
    why_, why_ms_ ? (long)since(now, why_ms_) : -1L,
    strict_ ? 1 : 0, tried_ ? 1 : 0, trial_since_ ? (long)(since(now, trial_since_) / 1000) : -1L, moves_,
    (strict_ && mode_ != AiMode::OFF && held(now)) ? held(now) : "", halted_,
    vis_.connected ? 1 : 0, vis_.fps, vis_.n_det, vis_.n_pose);
  if (n < 0 || n >= max) return 0;
  for (int i = 0; i < label_count(); i++) {      // the names in force
    int k = snprintf(out + n, (size_t)(max - n), "%s\"%s\"", i ? "," : "", label_name(i));
    if (k < 0 || n + k >= max) return 0;
    n += k;
  }
  // whose names they are (0 nobody's, 1 the model's own, 2 the code's), the model, and its own names
  int k = snprintf(out + n, (size_t)(max - n), "],\"lsrc\":%d,\"model\":\"%s\",\"mlabels\":[",
                   n_labels_ > 0 ? 2 : (n_mlabels_ > 0 ? 1 : 0), model_name_);
  if (k < 0 || n + k >= max) return 0;
  n += k;
  for (int i = 0; i < n_mlabels_; i++) {
    k = snprintf(out + n, (size_t)(max - n), "%s\"%s\"", i ? "," : "", mlabels_[i]);
    if (k < 0 || n + k >= max) return 0;
    n += k;
  }
  k = snprintf(out + n, (size_t)(max - n), "],\"cls\":[");
  if (k < 0 || n + k >= max) return 0;
  n += k;
  bool first = true;                       // classification results: [class, score]
  for (int i = 0; i < vis_.n_det && vis_.connected; i++) {
    if (vis_.det[i].has_box) continue;
    k = snprintf(out + n, (size_t)(max - n), "%s[%d,%d]", first ? "" : ",", vis_.det[i].cls, vis_.det[i].score);
    if (k < 0 || n + k >= max) return 0;
    n += k;
    first = false;
  }
  k = snprintf(out + n, (size_t)(max - n), "],\"logs\":[");
  if (k < 0 || n + k >= max) return 0;
  n += k;
  int shown = log_n_ < 6 ? log_n_ : 6;      // the newest six, newest first
  for (int i = 0; i < shown; i++) {
    const Line &l = logs_[(log_next_ - 1 - i + 16) % 8];
    k = snprintf(out + n, (size_t)(max - n), "%s[\"%s\",%ld]", i ? "," : "", l.text, (long)since(now, l.ms));
    if (k < 0 || n + k >= max) return 0;
    n += k;
  }
  k = snprintf(out + n, (size_t)(max - n), "]}");
  if (k < 0 || n + k >= max) return 0;
  return n + k;
}

}  // namespace hf

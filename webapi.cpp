#include "webapi.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace hf {

int wifi_name(const char *base, const uint8_t *mac, bool unique, char *out, int max) {
  if (max <= 0) return 0;
  int room = (max - 1 < 32 ? max - 1 : 32) - (unique ? 5 : 0);
  if (room < 0) room = 0;
  int n = 0;
  while (n < room && base[n]) {
    out[n] = base[n];
    n++;
  }
  if (unique && n + 5 <= max - 1) n += snprintf(out + n, 6, "-%02X%02X", mac[4], mac[5]);
  out[n] = 0;
  return n;
}

// the value of key in "k1=v1&k2=v2"; false if it is not there
static bool arg(const char *q, const char *key, char *val, size_t max) {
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

// a number from the query; anything that is not a plain finite number counts as absent
static bool num(const char *q, const char *key, float *v) {
  char buf[24];
  if (!arg(q, key, buf, sizeof(buf))) return false;
  char *end = 0;
  float f = strtof(buf, &end);
  if (end == buf || *end || !isfinite(f)) return false;
  *v = f;
  return true;
}

int api_command(Pilot &p, AiBox *box, uint32_t now, const char *query, char *out, int max) {
  char a[12] = "";
  const char *why = 0;
  // "w" marks a second screen (the code page on a laptop): it is not the pilot's phone, so it
  // must not keep the "phone is there" mark alive, it cannot switch the code to LIVE, and it
  // cannot take off, steer, change a limit or stop the motors. It can stop and land.
  char w[4] = "";
  bool watcher = arg(query, "w", w, sizeof(w));
  if (!watcher) p.phone_seen(now);
  if (!arg(query, "a", a, sizeof(a))) {
    why = "no command";
  } else if (watcher && strcmp(a, "ai") && strcmp(a, "stop") && strcmp(a, "land")) {
    why = "that is for the pilot's phone";          // a second screen may switch the code off or to DRY RUN, stop and land: nothing else
  } else if (!strcmp(a, "jog")) {
    float f = 0, r = 0, u = 0, t = 0;
    num(query, "f", &f); num(query, "r", &r); num(query, "u", &u); num(query, "t", &t);
    p.jog(now, f, r, u, t);
  } else if (!strcmp(a, "takeoff")) {
    // nh=1: the person has just agreed, on the page, to fly a quad with no flow sensor set up,
    // without position hold. It changes nothing on a quad that has the sensor.
    float nh = 0;
    num(query, "nh", &nh);
    why = p.takeoff(now, nh == 1);
  } else if (!strcmp(a, "trim")) {
    // without position hold: a step of trim forward or back (f), right or left (r), or back to none (z=1)
    float f = 0, r = 0, z = 0;
    num(query, "f", &f); num(query, "r", &r); num(query, "z", &z);
    why = p.trim(now, f > 0 ? 1 : (f < 0 ? -1 : 0), r > 0 ? 1 : (r < 0 ? -1 : 0), z == 1);
  } else if (!strcmp(a, "land")) {
    if (box && box->mode() == AiMode::LIVE) box->off("landing: LIVE switched off", now);
    why = p.land(now);
  } else if (!strcmp(a, "stop")) {
    if (box && box->mode() != AiMode::OFF) box->off("stopped by the pilot", now);
    why = p.stop(now);
  } else if (!strcmp(a, "kill")) {
    char k[8] = "";
    arg(query, "k", k, sizeof(k));
    if (!strcmp(k, "YES") && box && box->mode() != AiMode::OFF) box->off("motors off", now);
    why = strcmp(k, "YES") ? "not confirmed" : p.motors_off(now);
  } else if (!strcmp(a, "track")) {
    float on = 0, cls = -1;
    num(query, "on", &on); num(query, "cls", &cls);
    if (on != 0 && box && box->mode() == AiMode::LIVE) box->off("Track switched on: LIVE switched off", now);
    p.track(on != 0, (int)cls);
  } else if (!strcmp(a, "ai")) {
    float m = -1;
    if (!box) why = "no code on board";
    else if (!num(query, "m", &m) || (m != 0 && m != 1 && m != 2)) why = "no such mode";
    else if (watcher && m == 2) why = "LIVE is switched on the pilot's phone";
    else if (m == 2 && (p.nohold || p.no_sensor(now))) why = "no flow sensor: your code is not flown (DRY RUN works)";
    else {
      why = box->set_mode((AiMode)(int)m, p.state() == State::FLYING, now);
      if (!why && m == 2) p.track(false, -1);        // the participant's code takes Track's place
    }
  } else if (!strcmp(a, "set")) {
    float v;
    if (num(query, "alt", &v)) p.lim.takeoff_alt = v;
    if (num(query, "maxalt", &v)) p.lim.max_alt = v;
    if (num(query, "speed", &v)) p.lim.max_speed = v;
    if (num(query, "leash", &v)) p.lim.leash = v;
    if (num(query, "score", &v)) p.lim.min_score = (uint8_t)(v < 0 ? 0 : (v > 100 ? 100 : v));
    if (num(query, "dist", &v)) p.lim.keep_distance = v != 0;
    if (num(query, "flip", &v)) p.lim.flip = v != 0;
    p.clamp_limits();
  } else {
    why = "unknown command";
  }
  int n = why ? snprintf(out, (size_t)max, "{\"ok\":0,\"why\":\"%.60s\"}", why)
              : snprintf(out, (size_t)max, "{\"ok\":1}");
  return (n < 0 || n >= max) ? 0 : n;
}

}  // namespace hf

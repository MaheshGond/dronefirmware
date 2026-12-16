#include "vision.h"
#include <string.h>

namespace hf {

// ---- a small reader for the board's JSON -------------------------------------
// It only walks the text: nothing is copied and nothing is allocated, and every
// step is bounded by the end of the text, so a damaged reply cannot hurt.
namespace {

struct Cur { const char *p, *e; };

void ws(Cur &c) {
  while (c.p < c.e && (*c.p == ' ' || *c.p == '\t' || *c.p == '\r' || *c.p == '\n')) c.p++;
}

bool skip_string(Cur &c) {
  if (c.p >= c.e || *c.p != '"') return false;
  c.p++;
  while (c.p < c.e) {
    char ch = *c.p++;
    if (ch == '\\') { if (c.p < c.e) c.p++; }
    else if (ch == '"') return true;
  }
  return false;
}

bool number(Cur &c, double *v) {
  const char *s = c.p;
  bool neg = false;
  if (c.p < c.e && (*c.p == '-' || *c.p == '+')) { neg = (*c.p == '-'); c.p++; }
  double x = 0;
  int digits = 0;
  while (c.p < c.e && *c.p >= '0' && *c.p <= '9') { x = x * 10 + (*c.p - '0'); c.p++; digits++; }
  if (c.p < c.e && *c.p == '.') {
    c.p++;
    double f = 0.1;
    while (c.p < c.e && *c.p >= '0' && *c.p <= '9') { x += (*c.p - '0') * f; f *= 0.1; c.p++; digits++; }
  }
  if (!digits) { c.p = s; return false; }
  if (c.p < c.e && (*c.p == 'e' || *c.p == 'E')) {
    c.p++;
    bool eneg = false;
    if (c.p < c.e && (*c.p == '-' || *c.p == '+')) { eneg = (*c.p == '-'); c.p++; }
    int ex = 0;
    while (c.p < c.e && *c.p >= '0' && *c.p <= '9') { if (ex < 400) ex = ex * 10 + (*c.p - '0'); c.p++; }
    for (int i = 0; i < ex && i < 40; i++) x = eneg ? x / 10 : x * 10;
  }
  if (x > 1e9) x = 1e9;
  *v = neg ? -x : x;
  return true;
}

bool skip_value(Cur &c, int depth) {
  ws(c);
  if (c.p >= c.e || depth > 12) return false;
  char ch = *c.p;
  if (ch == '"') return skip_string(c);
  if (ch == '{' || ch == '[') {
    char close = (ch == '{') ? '}' : ']';
    c.p++;
    ws(c);
    if (c.p < c.e && *c.p == close) { c.p++; return true; }
    for (;;) {
      if (ch == '{') {
        ws(c);
        if (!skip_string(c)) return false;
        ws(c);
        if (c.p >= c.e || *c.p != ':') return false;
        c.p++;
      }
      if (!skip_value(c, depth + 1)) return false;
      ws(c);
      if (c.p >= c.e) return false;
      if (*c.p == ',') { c.p++; continue; }
      if (*c.p == close) { c.p++; return true; }
      return false;
    }
  }
  double d;
  if (number(c, &d)) return true;
  // true, false, null
  const char *s = c.p;
  while (c.p < c.e && *c.p >= 'a' && *c.p <= 'z') c.p++;
  return c.p > s;
}

// In the object that starts at obj (its '{'), find a key: val is left at its value.
bool find(Cur obj, const char *key, Cur *val) {
  ws(obj);
  if (obj.p >= obj.e || *obj.p != '{') return false;
  obj.p++;
  size_t kl = strlen(key);
  for (;;) {
    ws(obj);
    if (obj.p >= obj.e || *obj.p != '"') return false;
    const char *ks = obj.p + 1;
    if (!skip_string(obj)) return false;
    size_t len = (size_t)(obj.p - 1 - ks);
    ws(obj);
    if (obj.p >= obj.e || *obj.p != ':') return false;
    obj.p++;
    ws(obj);
    if (len == kl && !memcmp(ks, key, kl)) { *val = obj; return true; }
    if (!skip_value(obj, 1)) return false;
    ws(obj);
    if (obj.p < obj.e && *obj.p == ',') { obj.p++; continue; }
    return false;
  }
}

bool find_number(Cur obj, const char *key, double *v) {
  Cur c;
  return find(obj, key, &c) && number(c, v);
}

// numbers of a flat array "[a, b, ...]"; returns how many there were, storing the first max
int numbers(Cur c, double *out, int max) {
  ws(c);
  if (c.p >= c.e || *c.p != '[') return -1;
  c.p++;
  int n = 0;
  for (;;) {
    ws(c);
    if (c.p < c.e && *c.p == ']') return n;
    double d;
    if (!number(c, &d)) return -1;
    if (n < max) out[n] = d;
    n++;
    ws(c);
    if (c.p < c.e && *c.p == ',') { c.p++; continue; }
    if (c.p < c.e && *c.p == ']') return n;
    return -1;
  }
}

float clampd(double v, double lo, double hi) { return (float)(v < lo ? lo : (v > hi ? hi : v)); }

}  // namespace

bool vision_parse(const char *s, size_t len, VisionReply *out) {
  *out = VisionReply();
  if (!s || !len) return false;
  Cur root{s, s + len};
  while (root.p < root.e && *root.p != '{') root.p++;     // the board puts a carriage return first
  if (root.p >= root.e) return false;

  double d;
  if (!find_number(root, "type", &d)) return false;
  out->type = (int)d;
  if (find_number(root, "code", &d)) out->code = (int)d;
  Cur name;
  if (find(root, "name", &name) && name.p < name.e && *name.p == '"') {
    Cur end = name;
    if (skip_string(end)) {
      // the request's name is INVOKE; "INVOKE?" is a different question's answer
      size_t n = (size_t)(end.p - name.p) - 2;
      out->invoke = (n == 6 && !memcmp(name.p + 1, "INVOKE", 6));
    }
  }

  Cur data;
  if (!find(root, "data", &data)) return true;
  ws(data);
  if (data.p >= data.e || *data.p != '{') return true;

  Cur c;
  if (find(data, "boxes", &c)) {
    ws(c);
    if (c.p < c.e && *c.p == '[') {
      c.p++;
      for (;;) {
        ws(c);
        if (c.p >= c.e || *c.p != '[') break;
        double v[6];
        if (numbers(c, v, 6) >= 6) {
          if (out->n < 8) {
            Box &b = out->box[out->n++];
            b.cx = clampd(v[0], -10000, 10000);
            b.cy = clampd(v[1], -10000, 10000);
            b.w = clampd(v[2], 0, 10000);
            b.h = clampd(v[3], 0, 10000);
            b.score = (uint8_t)clampd(v[4], 0, 100);
            b.cls = (uint8_t)clampd(v[5], 0, 255);
          }
          out->total++;
        }
        if (!skip_value(c, 2)) break;
        ws(c);
        if (c.p < c.e && *c.p == ',') { c.p++; continue; }
        break;
      }
    }
  }

  // classification models: "classes": [[score, class], ...]   (the order Seeed's own library reads)
  if (find(data, "classes", &c)) {
    ws(c);
    if (c.p < c.e && *c.p == '[') {
      c.p++;
      for (;;) {
        ws(c);
        if (c.p >= c.e || *c.p != '[') break;
        double v[2];
        if (numbers(c, v, 2) >= 2 && out->n_cls < 8) {
          out->cls[out->n_cls].score = (uint8_t)clampd(v[0], 0, 100);
          out->cls[out->n_cls].cls = (uint8_t)clampd(v[1], 0, 255);
          out->n_cls++;
        }
        if (!skip_value(c, 2)) break;
        ws(c);
        if (c.p < c.e && *c.p == ',') { c.p++; continue; }
        break;
      }
    }
  }
  // pose models: "keypoints": [ [ [x,y,w,h,score,class], [ [x,y,score,n], ... ] ], ... ]
  if (find(data, "keypoints", &c)) {
    ws(c);
    if (c.p < c.e && *c.p == '[') {
      c.p++;
      for (;;) {
        ws(c);
        if (c.p >= c.e || *c.p != '[') break;
        Cur one = c;                       // one person: [ box, [points] ]
        one.p++;
        ws(one);
        double v[6];
        if (one.p < one.e && *one.p == '[' && numbers(one, v, 6) >= 6 && out->n_kp < 2) {
          VisionReply::Kp &k = out->kp[out->n_kp];
          k.box.cx = clampd(v[0], -10000, 10000);
          k.box.cy = clampd(v[1], -10000, 10000);
          k.box.w = clampd(v[2], 0, 10000);
          k.box.h = clampd(v[3], 0, 10000);
          k.box.score = (uint8_t)clampd(v[4], 0, 100);
          k.box.cls = (uint8_t)clampd(v[5], 0, 255);
          k.n = 0;
          if (skip_value(one, 3)) {
            ws(one);
            if (one.p < one.e && *one.p == ',') {
              one.p++;
              ws(one);
              if (one.p < one.e && *one.p == '[') {
                one.p++;
                for (;;) {
                  ws(one);
                  if (one.p >= one.e || *one.p != '[') break;
                  double q[3];
                  if (numbers(one, q, 3) >= 3 && k.n < 17) {
                    k.pt[k.n].x = clampd(q[0], -10000, 10000);
                    k.pt[k.n].y = clampd(q[1], -10000, 10000);
                    k.pt[k.n].score = (uint8_t)clampd(q[2], 0, 100);
                    k.n++;
                  }
                  if (!skip_value(one, 4)) break;
                  ws(one);
                  if (one.p < one.e && *one.p == ',') { one.p++; continue; }
                  break;
                }
              }
            }
          }
          out->n_kp++;
        }
        if (!skip_value(c, 2)) break;
        ws(c);
        if (c.p < c.e && *c.p == ',') { c.p++; continue; }
        break;
      }
    }
  }
  double wh[2];
  if (find(data, "resolution", &c) && numbers(c, wh, 2) >= 2) {        // older firmware
    out->w = (int)clampd(wh[0], 0, 10000);
    out->h = (int)clampd(wh[1], 0, 10000);
  } else if (find_number(data, "width", &wh[0]) && find_number(data, "height", &wh[1])) {   // newer
    out->w = (int)clampd(wh[0], 0, 10000);
    out->h = (int)clampd(wh[1], 0, 10000);
  }

  if (find(data, "image", &c)) {
    ws(c);
    out->image = (c.p + 1 < c.e && c.p[0] == '"' && c.p[1] != '"');    // a picture, not an empty string
    if (out->image) {
      Cur end = c;
      if (skip_string(end)) {
        out->img = c.p + 1;
        out->img_len = (size_t)(end.p - c.p) - 2;
      }
    }
  }
  return true;
}

int VisionLink::reply(const char *s, size_t len) {
  VisionReply r;
  if (!vision_parse(s, len, &r) || !r.invoke) return 0;
  if (r.type == 0) {                    // the board's answer to the request itself
    if (r.code != 0) { last = r; return -1; }
    return 0;                           // taken: the result follows as an event
  }
  if (r.type != 1) return 0;
  last = r;
  if (r.code != 0) return -1;
  misses = 0;
  if (asked_picture) pic_misses = r.image ? 0 : pic_misses + 1;       // asked for, and it came (or did not)
  else if (r.image) alt = !alt;         // it sent the picture unasked: ask the other way round next time
  return 1;
}

void VisionLink::timed_out() {
  if (asked_picture) {                  // a picture request unanswered says nothing about the plain ones
    pic_misses++;
    return;
  }
  if (++misses >= 3) {
    misses = 0;
    alt = !alt;
  }
}

int b64_decode(const char *in, size_t n, uint8_t *out, size_t max) {
  uint32_t acc = 0;
  int bits = 0;
  size_t o = 0;
  for (size_t i = 0; i < n; i++) {
    char ch = in[i];
    int v;
    if (ch >= 'A' && ch <= 'Z') v = ch - 'A';
    else if (ch >= 'a' && ch <= 'z') v = ch - 'a' + 26;
    else if (ch >= '0' && ch <= '9') v = ch - '0' + 52;
    else if (ch == '+' || ch == '-') v = 62;
    else if (ch == '/' || ch == '_') v = 63;
    else if (ch == '=') break;                        // padding: the end
    else if (ch == '\\' || ch == '\r' || ch == '\n') continue;   // "\/" in JSON, and line ends
    else return -1;
    acc = (acc << 6) | (uint32_t)v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (o >= max) return -2;
      out[o++] = (uint8_t)((acc >> bits) & 0xFF);
    }
  }
  return (int)o;
}

void VisionLink::links(bool serial_possible, bool serial_first) {
  both = serial_possible;
  on_serial = serial_possible && serial_first;
  fails = 0;
}

bool VisionLink::start_failed() {
  if (!both) return false;
  if (++fails < 4) return false;
  fails = 0;
  on_serial = !on_serial;
  return true;
}

// ---------------------------------------------------------------- the model's own account of itself
// a JSON string that starts at s[i] == '"': copied without its quotes, plain printable characters
// only, at most room - 1 of them. Returns the index after the closing quote, or -1.
static long json_string(const char *s, long n, long i, char *out, size_t room) {
  if (i >= n || s[i] != '"') return -1;
  size_t o = 0;
  for (i++; i < n; i++) {
    char c = s[i];
    if (c == '"') {
      if (room) out[o] = 0;
      return i + 1;
    }
    if (c == '\\' && i + 1 < n) {                 // an escape: the character after it, a \uXXXX as a blank
      c = s[++i];
      if (c == 'u') { i += 4; c = ' '; }
      else if (c == 'n' || c == 't' || c == 'r') c = ' ';
    }
    if ((unsigned char)c < 32 || (unsigned char)c > 126) c = ' ';
    if (room && o + 1 < room) out[o++] = c;
  }
  return -1;
}

// where the value of `key` ("\"classes\"") begins in a JSON text, or -1
static long json_value(const char *s, long n, const char *key) {
  size_t kl = strlen(key);
  for (long i = 0; i + (long)kl < n; i++) {
    if (s[i] != '"' || strncmp(s + i, key, kl) != 0) continue;
    long j = i + (long)kl;
    while (j < n && (s[j] == ' ' || s[j] == '\t')) j++;
    if (j < n && s[j] == ':') {
      j++;
      while (j < n && (s[j] == ' ' || s[j] == '\t' || s[j] == '\n' || s[j] == '\r')) j++;
      return j;
    }
  }
  return -1;
}

bool model_info_parse(const char *s, size_t len, ModelInfo *out) {
  *out = ModelInfo();
  if (!s || len < 20) return false;
  long n = (long)len;
  long nm = json_value(s, n, "\"name\"");
  char what[12] = "";
  if (nm < 0 || json_string(s, n, nm, what, sizeof(what)) < 0 || strcmp(what, "INFO?") != 0) return false;
  long at = json_value(s, n, "\"info\"");
  if (at < 0 || s[at] != '"') return true;                   // a reply, and no text in it
  long end = at + 1;
  while (end < n && s[end] != '"') end++;
  if (end >= n || end == at + 1) return true;
  static uint8_t text[3072];                                 // (one caller at a time: the camera task)
  int tn = b64_decode(s + at + 1, (size_t)(end - at - 1), text, sizeof(text) - 1);
  if (tn <= 2) return true;
  text[tn] = 0;
  const char *t = (const char *)text;
  long v = json_value(t, tn, "\"model_name\"");
  if (v >= 0) json_string(t, tn, v, out->name, sizeof(out->name));
  v = json_value(t, tn, "\"classes\"");
  if (v >= 0 && t[v] == '[') {
    long i = v + 1;
    while (i < tn && out->n_classes < 32) {
      while (i < tn && (t[i] == ' ' || t[i] == ',' || t[i] == '\n' || t[i] == '\r' || t[i] == '\t')) i++;
      if (i >= tn || t[i] != '"') break;                     // "]" or anything that is not a name: the list is over
      long nx = json_string(t, tn, i, out->classes[out->n_classes], sizeof(out->classes[0]));
      if (nx < 0) break;
      out->n_classes++;
      i = nx;
    }
  }
  out->have = out->name[0] != 0 || out->n_classes > 0;
  return true;
}

}  // namespace hf

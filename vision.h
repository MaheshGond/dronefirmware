// vision: reading what the camera board (Grove Vision AI V2) answers.
//
// Plain C++ with no Arduino in it, like the pilot, so it is tested on a computer
// against replies in both shapes the board's firmware has used (tests/).
// The sketch only carries the bytes: it sends request() and hands every reply
// it gets to reply().
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "pilot.h"

namespace hf {

struct VisionReply {
  int type = -1;          // 0 the answer to a command, 1 an event (a picture's result), 2 a log line
  int code = -1;          // 0 means fine
  bool invoke = false;    // it belongs to a detection request
  int n = 0;              // boxes kept, 8 at most
  int total = 0;          // boxes the board sent
  Box box[8];
  // classification models answer with classes and no boxes: score 0 to 100, class number
  int n_cls = 0;
  struct Cls { uint8_t score, cls; } cls[8];
  // pose models answer with keypoints: a box and up to 17 points (x, y in pixels, score)
  int n_kp = 0;
  struct Kp {
    Box box;
    int n;
    struct Pt { float x, y; uint8_t score; } pt[17];
  } kp[2];
  int w = 0, h = 0;       // the picture's size in pixels; 0 if the reply did not say
  bool image = false;     // the reply carried the picture itself
  // The picture as the board sent it (a JPEG as base64 text). It points INTO the text that
  // was parsed and is good only as long as that text is: copy it out at once.
  const char *img = nullptr;
  size_t img_len = 0;
};

// Reads one reply, which is one JSON object.  False if it is not one.
bool vision_parse(const char *s, size_t len, VisionReply *out);

// What the model on the camera board says of itself. SenseCraft stores a small text with every
// model it puts on the board (its name, its class names in the model's own order); the board
// hands it back for AT+INFO? as base64 inside its reply. With it nobody has to type the class
// names, or get their order wrong. A model put on the board another way may carry none.
struct ModelInfo {
  bool have = false;            // the reply carried such a text
  char name[48] = {0};          // "Face Detection--Swift YOLO"
  int n_classes = 0;
  char classes[32][16];         // "face"
};
// False if `s` is not the board's reply to AT+INFO?. True with have == false: a reply without the text.
bool model_info_parse(const char *s, size_t len, ModelInfo *out);

// The board's firmware has read the detection request in two ways:
//   older:  AT+INVOKE=<times>,<only when the result changed>,<result only>
//   newer:  AT+INVOKE=<times>,<result only>
// "1,1,0" is "result only" to the newer one, but "only on change, with the
// picture" to the older.  "1,0,1" is "result only" to the older one, but "with the
// picture" to the newer.  Which firmware is on a board cannot be asked, so this
// starts with the first and swaps whenever a reply carries the picture, or no
// result comes three times running.
class VisionLink {
 public:
  // The request to send now. with_picture: ask for the picture as well ("1,0,0" means that to
  // both firmwares: once, not only on change, not result only). Used on the ground only, for
  // the phone's page: a reply with the picture takes several times as long to fetch.
  const char *request(bool with_picture = false) {
    asked_picture = with_picture;
    if (with_picture) return "AT+INVOKE=1,0,0\r\n";
    return alt ? "AT+INVOKE=1,0,1\r\n" : "AT+INVOKE=1,1,0\r\n";
  }
  // false once three picture requests running got no answer: stop asking for pictures
  bool picture_ok() const { return pic_misses < 3; }
  void picture_retry() { pic_misses = 0; }
  // One reply from the board.  Returns 1 when `last` holds a picture's result,
  // -1 when the board refused (last.code says why), 0 for anything else.
  int reply(const char *s, size_t len);
  void timed_out();       // no result came for the last request
  bool alternate() const { return alt; }
  VisionReply last;

  // The board can talk to the XIAO two ways through its socket: over I2C, or on its
  // serial pins.  Which of the two a board answers on depends on its firmware and
  // cannot be known beforehand.  So when the board has not answered four starts
  // running on one, the other is tried, and so on until one answers.
  //   serial_possible: false when the flight controller's wires are on the serial
  //                    pins (the earlier plan); then I2C is the only way.
  //   serial_first:    which way to begin with.
  void links(bool serial_possible, bool serial_first);
  bool serial() const { return on_serial; }   // the way to use now
  bool start_failed();    // a start got no answer; true when the other way is now to be tried
  void started() { fails = 0; }               // a start was answered

 private:
  bool alt = false;
  int misses = 0;
  bool asked_picture = false;
  int pic_misses = 0;
  bool both = false, on_serial = false;
  int fails = 0;
};

// Base64 text to bytes (the picture). Returns the number of bytes, -1 if the text is not
// base64, -2 if it does not fit in max.
int b64_decode(const char *in, size_t n, uint8_t *out, size_t max);

}  // namespace hf

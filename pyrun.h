// A participant's MicroPython script, run inside the companion.
//
// The script is plain Python text. It is run once when it is loaded and then about ten times
// a second: its function loop() if it defines one, otherwise the whole script again. All it
// can do to the quad goes through the functions of pyrun_host_t, which the companion fills in
// with the participant API (so every request ends up as a wish in the aibox, and the pilot
// decides). There are no flips or tricks in its vocabulary: only gentle moves, stop and land.
//
// Everything here runs in ONE task (the participant's), except pyrun_abort(), which any task
// may call to stop a script that does not come back.
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  void *ctx;
  // is something with this name seen now, with at least this score (0..100), for at least hold_ms?
  int (*sees)(void *ctx, const char *label, int min_score, int hold_ms);
  // where is it: xyss = x, y (-1..+1, x right, y down), size (0..1), score (0..100). label "" = the strongest thing. 1 if found.
  int (*find)(void *ctx, const char *label, float *xyss, char *name, int name_room);
  // a gentle move: forward, right, up in m/s, turn in degrees a second (clockwise), for so long; it replaces the move before
  void (*move)(void *ctx, float fwd, float right, float up, float turn_dps, int ms, const char *what);
  void (*stop)(void *ctx);
  void (*land)(void *ctx);
  void (*say)(void *ctx, const char *text);       // the one status line on the phone
  void (*print)(void *ctx, const char *text);     // a line for the message list
  void (*labels)(void *ctx, int n, const char *const *names);   // the model's class names, in the model's order
  float (*number)(void *ctx, int which);          // 0 height m, 1 battery V, 2 flying (0/1), 3 detections in sight
  uint32_t (*now_ms)(void *ctx);
} pyrun_host_t;

enum { PYRUN_NONE = 0, PYRUN_RUNNING = 1, PYRUN_STOPPED = 2 };

void pyrun_init(void *heap, size_t heap_size);     // once: the memory scripts may use
// Load a script and run it once. stack_top: an address in the calling task's outermost frame;
// stack_room: bytes of stack the script may use below it. 1 = running, 0 = stopped (see pyrun_error).
int pyrun_load(const char *src, const pyrun_host_t *host, void *stack_top, size_t stack_room);
int pyrun_tick(void);                               // one turn; 1 = still running
void pyrun_set_stack(void *stack_top, size_t stack_room);   // if the caller's outermost frame has moved since pyrun_load
void pyrun_unload(void);
int pyrun_state(void);
const char *pyrun_error(void);                      // "line 3: NameError: name 'lefft' isn't defined", or ""
int pyrun_error_line(void);                         // 0 if unknown
void pyrun_abort(void);                             // from any task: stop the script at its next step
unsigned pyrun_mem_used(void);

#ifdef __cplusplus
}
#endif

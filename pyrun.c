// See pyrun.h. MicroPython 1.26.1 (MIT licence, micropython_embed/LICENSE), built as a library:
// this file is its only door to the outside.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "py/compile.h"
#include "py/cstack.h"
#include "py/gc.h"
#include "py/mphal.h"
#include "py/objstr.h"
#include "py/runtime.h"
#include "shared/runtime/gchelper.h"

#include "pyrun.h"

static const pyrun_host_t *H;
static void *heap_at;
static size_t heap_len;
static int inited, state;
static char err[220];
static int err_line;
static char outbuf[100];
static int outlen;
static uint32_t t0;
static volatile int busy;       // a script is being run right now (the only time an abort means anything)

// ---------------------------------------------------------------- what MicroPython asks of its port
static void flush_out(void) {
  if (outlen > 0 && H && H->print) {
    outbuf[outlen] = 0;
    H->print(H->ctx, outbuf);
  }
  outlen = 0;
}

// print(...) in a script: collected into lines for the phone's message list
void mp_hal_stdout_tx_strn_cooked(const char *str, size_t len) {
  for (size_t i = 0; i < len; i++) {
    char c = str[i];
    if (c == '\r') continue;
    if (c == '\n') { flush_out(); continue; }
    if (outlen < (int)sizeof(outbuf) - 1) outbuf[outlen++] = c;
  }
}

mp_uint_t mp_hal_stdout_tx_strn(const char *str, size_t len) {
  mp_hal_stdout_tx_strn_cooked(str, len);
  return len;
}

#if defined(__XTENSA__)
// An ESP32 keeps the callers' registers in "windows" that reach the stack only when they are
// pushed out. Going eight calls deep pushes them all out; then the stack holds every pointer.
// (As MicroPython's own ESP32 port does it.)
static void __attribute__((noinline)) gc_collect_inner(int level) {
  volatile uintptr_t here = 0;
  if (level < 8) {
    gc_collect_inner(level + 1);
    if (level != 0 || here != 0) return;
    return;
  }
  uintptr_t sp = (uintptr_t)&here;
  gc_collect_root((void **)sp, ((uintptr_t)MP_STATE_THREAD(stack_top) - sp) / sizeof(uintptr_t));
}
#endif

void gc_collect(void) {
  gc_collect_start();
#if defined(__XTENSA__)
  gc_collect_inner(0);
#else
  gc_helper_collect_regs_and_stack();
#endif
  gc_collect_end();
}

// an exception with nobody to catch it: cannot happen while every entry below pushes a handler
void nlr_jump_fail(void *val) {
  (void)val;
  abort();
}

// ---------------------------------------------------------------- helpers
static const char *label_of(mp_obj_t o, char *room, size_t n) {
  if (mp_obj_is_str(o)) return mp_obj_str_get_str(o);
  snprintf(room, n, "#%d", (int)mp_obj_get_int(o));      // a class number in place of a name
  return room;
}

static float num(mp_obj_t o) { return (float)mp_obj_get_float(o); }

typedef struct { char *at; size_t room, used; } sink_t;
static void sink_put(void *env, const char *s, size_t n) {
  sink_t *k = (sink_t *)env;
  for (size_t i = 0; i < n && k->used + 1 < k->room; i++) k->at[k->used++] = (s[i] == '\n' || s[i] == '\r') ? ' ' : s[i];
  k->at[k->used] = 0;
}

// any Python value as text (what str() would give)
static void text_of(mp_obj_t o, char *room, size_t n) {
  sink_t k = {room, n, 0};
  mp_print_t pr = {&k, sink_put};
  room[0] = 0;
  mp_obj_print_helper(&pr, o, PRINT_STR);
}

static void take_error(mp_obj_t exc) {
  err_line = 0;
  if (exc == MP_OBJ_NULL) {
    snprintf(err, sizeof(err), "stopped: your code did not come back. Is there a loop that never ends (while True)? It is run ten times a second by itself.");
    return;
  }
  char what[170];
  sink_t k = {what, sizeof(what), 0};
  mp_print_t pr = {&k, sink_put};
  what[0] = 0;
  mp_obj_print_helper(&pr, exc, PRINT_EXC);
  if (mp_obj_is_exception_instance(exc)) {
    size_t n = 0, *tb = NULL;
    mp_obj_exception_get_traceback(exc, &n, &tb);
    if (n >= 3) err_line = (int)tb[1];
  }
  // what a script written for a desk computer runs into first, with the way out
  const char *hint = "";
  if (!strncmp(what, "ImportError", 11)) hint = ". Nothing needs importing here: sees(), left(), right(), stop() and the rest are already there";
  if (err_line > 0) snprintf(err, sizeof(err), "line %d: %s%s", err_line, what, hint);
  else snprintf(err, sizeof(err), "%s%s", what, hint);
}

// ---------------------------------------------------------------- the vocabulary a script has
static mp_obj_t f_sees(size_t n, const mp_obj_t *a) {
  char room[12];
  const char *l = label_of(a[0], room, sizeof(room));
  return mp_obj_new_bool(H->sees(H->ctx, l, n > 1 ? (int)mp_obj_get_int(a[1]) : 60, 0));
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(f_sees_obj, 1, 2, f_sees);

static mp_obj_t f_seen_for(size_t n, const mp_obj_t *a) {
  char room[12];
  const char *l = label_of(a[0], room, sizeof(room));
  float s = n > 1 ? num(a[1]) : 0.5f;
  if (!(s >= 0)) s = 0;
  if (s > 60) s = 60;
  return mp_obj_new_bool(H->sees(H->ctx, l, 60, (int)(s * 1000)));
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(f_seen_for_obj, 1, 2, f_seen_for);

static mp_obj_t f_what(void) {
  float v[4];
  char name[40];
  name[0] = 0;
  if (!H->find(H->ctx, "", v, name, sizeof(name))) name[0] = 0;
  return mp_obj_new_str(name, strlen(name));
}
static MP_DEFINE_CONST_FUN_OBJ_0(f_what_obj, f_what);

static mp_obj_t f_score(size_t n, const mp_obj_t *a) {
  float v[4];
  char name[40], room[12];
  const char *l = n > 0 ? label_of(a[0], room, sizeof(room)) : "";
  return mp_obj_new_int(H->find(H->ctx, l, v, name, sizeof(name)) ? (int)v[3] : 0);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(f_score_obj, 0, 1, f_score);

static mp_obj_t f_where(size_t n, const mp_obj_t *a) {
  float v[4];
  char name[40], room[12];
  const char *l = n > 0 ? label_of(a[0], room, sizeof(room)) : "";
  if (!H->find(H->ctx, l, v, name, sizeof(name))) return mp_const_none;
  mp_obj_t t[3] = {mp_obj_new_float(v[0]), mp_obj_new_float(v[1]), mp_obj_new_float(v[2])};
  return mp_obj_new_tuple(3, t);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(f_where_obj, 0, 1, f_where);

// a move lasts half a second unless it is asked for again: a script that stops asking stops the quad
#define STEP_MS 500
#define ONE_WAY(name, f, r, u, t, dflt)                                              \
  static mp_obj_t f_##name(size_t n, const mp_obj_t *a) {                            \
    float v = n > 0 ? num(a[0]) : (dflt);                                            \
    if (!(v >= 0)) v = 0;                                                            \
    H->move(H->ctx, (f) * v, (r) * v, (u) * v, (t) * v, STEP_MS, #name);             \
    return mp_const_none;                                                            \
  }                                                                                  \
  static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(f_##name##_obj, 0, 1, f_##name);
ONE_WAY(forward, 1, 0, 0, 0, 0.2f)
ONE_WAY(back, -1, 0, 0, 0, 0.2f)
ONE_WAY(right, 0, 1, 0, 0, 0.2f)
ONE_WAY(left, 0, -1, 0, 0, 0.2f)
ONE_WAY(up, 0, 0, 1, 0, 0.15f)
ONE_WAY(down, 0, 0, -1, 0, 0.15f)
ONE_WAY(turn_right, 0, 0, 0, 1, 30.0f)
ONE_WAY(turn_left, 0, 0, 0, -1, 30.0f)

static mp_obj_t f_move(size_t n, const mp_obj_t *a) {
  H->move(H->ctx, n > 0 ? num(a[0]) : 0, n > 1 ? num(a[1]) : 0, n > 2 ? num(a[2]) : 0, n > 3 ? num(a[3]) : 0, STEP_MS, "move");
  return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(f_move_obj, 0, 4, f_move);

static mp_obj_t f_stop(void) { H->stop(H->ctx); return mp_const_none; }
static MP_DEFINE_CONST_FUN_OBJ_0(f_stop_obj, f_stop);

static mp_obj_t f_land(void) { H->land(H->ctx); return mp_const_none; }
static MP_DEFINE_CONST_FUN_OBJ_0(f_land_obj, f_land);

static mp_obj_t f_say(size_t n, const mp_obj_t *a) {
  char line[60];
  size_t used = 0;
  line[0] = 0;
  for (size_t i = 0; i < n && used + 2 < sizeof(line); i++) {
    if (i) line[used++] = ' ';
    text_of(a[i], line + used, sizeof(line) - used);
    used += strlen(line + used);
  }
  H->say(H->ctx, line);
  return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(f_say_obj, 0, 8, f_say);

static mp_obj_t f_labels(size_t n, const mp_obj_t *a) {
  const char *names[12];
  if (n > 12) n = 12;
  for (size_t i = 0; i < n; i++) names[i] = mp_obj_str_get_str(a[i]);
  H->labels(H->ctx, (int)n, names);
  return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(f_labels_obj, 0, 12, f_labels);

static mp_obj_t f_seconds(void) { return mp_obj_new_float((float)(H->now_ms(H->ctx) - t0) / 1000.0f); }
static MP_DEFINE_CONST_FUN_OBJ_0(f_seconds_obj, f_seconds);
static mp_obj_t f_height(void) { return mp_obj_new_float(H->number(H->ctx, 0)); }
static MP_DEFINE_CONST_FUN_OBJ_0(f_height_obj, f_height);
static mp_obj_t f_battery(void) { return mp_obj_new_float(H->number(H->ctx, 1)); }
static MP_DEFINE_CONST_FUN_OBJ_0(f_battery_obj, f_battery);
static mp_obj_t f_flying(void) { return mp_obj_new_bool(H->number(H->ctx, 2) > 0.5f); }
static MP_DEFINE_CONST_FUN_OBJ_0(f_flying_obj, f_flying);
static mp_obj_t f_count(void) { return mp_obj_new_int((int)H->number(H->ctx, 3)); }
static MP_DEFINE_CONST_FUN_OBJ_0(f_count_obj, f_count);

// The things a script written for a desk computer reaches for first, with a plain answer.
static mp_obj_t f_no_sleep(size_t n, const mp_obj_t *a) {
  (void)n; (void)a;
  mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("no sleeping or waiting here: your code is run ten times a second by itself. Use seconds() to time things"));
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(f_no_sleep_obj, 0, 2, f_no_sleep);

static const struct { const char *name; mp_const_obj_t fun; } VOCAB[] = {
  {"sees", &f_sees_obj}, {"seen_for", &f_seen_for_obj}, {"what", &f_what_obj}, {"score", &f_score_obj}, {"where", &f_where_obj},
  {"forward", &f_forward_obj}, {"back", &f_back_obj}, {"left", &f_left_obj}, {"right", &f_right_obj},
  {"up", &f_up_obj}, {"down", &f_down_obj}, {"turn_left", &f_turn_left_obj}, {"turn_right", &f_turn_right_obj},
  {"move", &f_move_obj}, {"stop", &f_stop_obj}, {"hover", &f_stop_obj}, {"land", &f_land_obj},
  {"say", &f_say_obj}, {"labels", &f_labels_obj},
  {"seconds", &f_seconds_obj}, {"height", &f_height_obj}, {"battery", &f_battery_obj}, {"flying", &f_flying_obj}, {"count", &f_count_obj},
  {"sleep", &f_no_sleep_obj}, {"wait", &f_no_sleep_obj}, {"delay", &f_no_sleep_obj},
};

static mp_map_elem_t *global_named(const char *name) {
  return mp_map_lookup(&mp_globals_get()->map, MP_OBJ_NEW_QSTR(qstr_from_str(name)), MP_MAP_LOOKUP);
}

// ---------------------------------------------------------------- loading and running
void pyrun_init(void *heap, size_t heap_size) {
  heap_at = heap;
  heap_len = heap_size;
}

void pyrun_unload(void) {
  if (inited) mp_deinit();
  inited = 0;
  state = PYRUN_NONE;
  err[0] = 0;
  err_line = 0;
  outlen = 0;
}

int pyrun_load(const char *src, const pyrun_host_t *host, void *stack_top, size_t stack_room) {
  pyrun_unload();
  if (!heap_at || !src || !host) return 0;
  H = host;
  mp_cstack_init_with_top(stack_top, stack_room);
  gc_init(heap_at, (uint8_t *)heap_at + heap_len);
  mp_init();
  inited = 1;
  t0 = H->now_ms(H->ctx);
  for (size_t i = 0; i < sizeof(VOCAB) / sizeof(VOCAB[0]); i++)
    mp_store_global(qstr_from_str(VOCAB[i].name), MP_OBJ_FROM_PTR(VOCAB[i].fun));
  nlr_buf_t nlr;
  nlr_set_abort(&nlr);
  busy = 1;
  if (nlr_push(&nlr) == 0) {
    qstr name = qstr_from_str("your code");
    mp_lexer_t *lex = mp_lexer_new_from_str_len(name, src, strlen(src), 0);
    mp_parse_tree_t tree = mp_parse(lex, MP_PARSE_FILE_INPUT);
    mp_obj_t code = mp_compile(&tree, name, false);
    mp_store_global(qstr_from_str("__code__"), code);   // kept where the memory collector can see it
    mp_call_function_0(code);                           // the first run
    nlr_pop();
    busy = 0;
    nlr_set_abort(NULL);
    flush_out();
    state = PYRUN_RUNNING;
    return 1;
  }
  busy = 0;
  nlr_set_abort(NULL);
  flush_out();
  take_error((mp_obj_t)nlr.ret_val);
  state = PYRUN_STOPPED;
  return 0;
}

void pyrun_set_stack(void *stack_top, size_t stack_room) {
  if (inited) mp_cstack_init_with_top(stack_top, stack_room);
}

int pyrun_tick(void) {
  if (state != PYRUN_RUNNING) return 0;
  MP_STATE_VM(vm_abort) = false;        // (an abort that came between two turns is not meant for this one)
  nlr_buf_t nlr;
  nlr_set_abort(&nlr);
  busy = 1;
  if (nlr_push(&nlr) == 0) {
    mp_map_elem_t *loop = global_named("loop");
    if (loop && mp_obj_is_callable(loop->value)) {
      mp_call_function_0(loop->value);
    } else {
      mp_map_elem_t *code = global_named("__code__");
      if (code) mp_call_function_0(code->value);
    }
    nlr_pop();
    busy = 0;
    nlr_set_abort(NULL);
    flush_out();
    return 1;
  }
  busy = 0;
  nlr_set_abort(NULL);
  flush_out();
  take_error((mp_obj_t)nlr.ret_val);
  state = PYRUN_STOPPED;
  return 0;
}

int pyrun_state(void) { return state; }
const char *pyrun_error(void) { return err; }
int pyrun_error_line(void) { return err_line; }

void pyrun_abort(void) {
  if (inited && busy) mp_sched_vm_abort();
}

unsigned pyrun_mem_used(void) {
  if (!inited) return 0;
  gc_info_t info;
  gc_info(&info);
  return (unsigned)info.used;
}

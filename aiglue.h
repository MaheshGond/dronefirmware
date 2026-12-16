// The few things the participant API (src/api/) needs from the sketch: the door to the
// pilot (the aibox) and the lock that goes round every use of it.
#pragma once
#include "aibox.h"

namespace hf {
AiBox &ai_box();
void ai_lock();
void ai_unlock();
struct AiHold {
  AiHold() { ai_lock(); }
  ~AiHold() { ai_unlock(); }
};
// Runs the participant's two functions (src/user/user_behavior.cpp) for ever, at the
// lowest priority. Defined in src/api/drone_api.cpp.
void userTask(void *);
// Set while the participant's code is being run, in memory that outlives a restart: a
// crash in there is then known at the next start.
void user_mark(bool inside);
void user_mark_py(bool python);            // inside, and it is a MicroPython script that is being run
}  // namespace hf

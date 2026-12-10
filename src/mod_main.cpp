// PROBE (Task 1): logs raw key events so KeyAction values can be confirmed.
// Replaced by the real wiring in Task 4.
#include "keys.h"
#include "launcher_api.h"

namespace {
bool onKey(void*, int key, int action) {
  ts::api::log("key=%d action=%d locked=%d", key, action,
               ts::api::isMouseLocked(ts::api::primaryWindow()) ? 1 : 0);
  return false;  // never swallow
}
void onWindow(void*) {
  ts::api::addKeyboardCallback(ts::api::primaryWindow(), nullptr, onKey);
  ts::api::log("probe: keyboard callback registered");
}
}  // namespace

extern "C" {
__attribute__((visibility("default"))) void mod_preinit() {}
__attribute__((visibility("default"))) void mod_init() {
  if (!ts::api::init()) {
    ts::api::log("gamewindow API missing; mod disabled");
    return;
  }
  ts::api::log("probe: mod_init ok");
  ts::api::addWindowCreationCallback(nullptr, onWindow);
}
}

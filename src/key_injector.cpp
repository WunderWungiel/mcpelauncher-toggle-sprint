// Synthetic key down/up. Layouts and sequence mirror mcpelauncher-client's
// WindowCallbacks::onKeyboard direct-keyboard path (src/symbols.h).
// The GameActivity route is NOT implemented: its struct layouts could not be
// copied from the launcher's headers, so that case reports Backend::None.
#include "key_injector.h"

#include <dlfcn.h>
#include <vector>

#include "launcher_api.h"

namespace ts::inject {
namespace {
struct InputEvent {
  int event;
  unsigned int key;
  int controllerId;
  int modShift, modCtrl, modAlt;
};
struct LegacyInputEvent {
  int event;
  unsigned int key;
  int controllerId;
};

Backend g_backend = Backend::None;
bool g_legacy = false;
int* g_states = nullptr;
int* g_controllerId = nullptr;
std::vector<InputEvent>* g_inputs = nullptr;
std::vector<LegacyInputEvent>* g_inputsLegacy = nullptr;
}  // namespace

Backend install() {
  void* mc = api::minecraftHandle();
  if (!mc) return g_backend = Backend::None;
  g_states = static_cast<int*>(dlsym(mc, "_ZN8Keyboard7_statesE"));
  void* inputs = dlsym(mc, "_ZN8Keyboard7_inputsE");
  g_controllerId = static_cast<int*>(dlsym(mc, "_ZN8Keyboard17_gameControllerIdE"));
  if (!g_states || !inputs || !g_controllerId) return g_backend = Backend::None;
  g_legacy = dlsym(mc, "bgfx_init") == nullptr;
  if (g_legacy)
    g_inputsLegacy = static_cast<std::vector<LegacyInputEvent>*>(inputs);
  else
    g_inputs = static_cast<std::vector<InputEvent>*>(inputs);
  return g_backend = Backend::DirectKeyboard;
}

Backend backend() { return g_backend; }

const char* backendName(Backend b) {
  switch (b) {
    case Backend::DirectKeyboard: return "DirectKeyboard";
    case Backend::GameActivity: return "GameActivity";
    default: return "None";
  }
}

bool send(int keyCode, bool down) {
  if (g_backend != Backend::DirectKeyboard) return false;
  const unsigned key = static_cast<unsigned>(keyCode) & 0xff;
  const int ev = down ? 1 : 0;
  if (g_legacy) {
    LegacyInputEvent e{};
    e.event = ev;
    e.key = key;
    e.controllerId = *g_controllerId;
    g_inputsLegacy->push_back(e);
  } else {
    InputEvent e{};
    e.modShift = g_states[16];
    e.modCtrl = g_states[17];
    e.modAlt = g_states[18];
    e.event = ev;
    e.key = key;
    e.controllerId = *g_controllerId;
    g_inputs->push_back(e);
  }
  g_states[key] = ev;
  return true;
}
}  // namespace ts::inject

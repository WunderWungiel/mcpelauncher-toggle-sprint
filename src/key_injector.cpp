// Synthetic key down/up.
//
// DirectKeyboard (older games): layouts and sequence mirror mcpelauncher-client's
// WindowCallbacks::onKeyboard direct-keyboard path (src/symbols.h).
//
// GameActivity (newer games, e.g. 1.26.70): the game drains key events with
// android_app_swap_input_buffers() once per frame. We redirect the game's import
// of that function; our wrapper hands queued events to the game's own key
// callback (the same one the launcher's events reach), then calls the original.
// Layouts were read from the 1.26.70.3 x86_64 binary and are checked at runtime.
#include "key_injector.h"

#include <dlfcn.h>
#include <time.h>

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "got_hook.h"
#include "keymap.h"
#include "launcher_api.h"

namespace ts::inject {
namespace {
// --- GameActivity layouts (game-activity glue bundled in libminecraftpe.so) ---
struct GameActivityKeyEvent {  // 0x40 bytes
  int32_t deviceId;
  int32_t source;
  int32_t action;  // AKEY_EVENT_ACTION_DOWN = 0, _UP = 1
  int64_t eventTime;  // ns
  int64_t downTime;   // ns
  int32_t flags;
  int32_t metaState;
  int32_t modifiers;
  int32_t repeatCount;
  int32_t keyCode;
  int32_t scanCode;
  int32_t unicodeChar;
};
static_assert(sizeof(GameActivityKeyEvent) == 0x40, "key event layout");
static_assert(offsetof(GameActivityKeyEvent, keyCode) == 0x30, "key event layout");

struct InputBuffer {  // android_input_buffer, 0x30 bytes
  void* motionEvents;
  uint64_t motionEventsCount;
  uint64_t motionEventsBufferSize;
  GameActivityKeyEvent* keyEvents;
  uint64_t keyEventsCount;
  uint64_t keyEventsBufferSize;
};

constexpr size_t kAppActivity = 0x10;        // android_app::activity
constexpr size_t kActivityInstance = 0x38;   // GameActivity::instance (== android_app)
constexpr size_t kCallbacksOnKeyDown = 0x70; // GameActivityCallbacks::onKeyDown
constexpr size_t kCallbacksOnKeyUp = 0x78;   // GameActivityCallbacks::onKeyUp
constexpr int kSourceKeyboard = 0x101;       // AINPUT_SOURCE_KEYBOARD

using SwapFn = InputBuffer* (*)(void* app);
using OnKeyFn = bool (*)(void* activity, const GameActivityKeyEvent* event);

SwapFn g_origSwap = nullptr;
std::mutex g_gaMutex;  // guards the fields below
std::vector<GameActivityKeyEvent> g_pending;
GameActivityKeyEvent g_template = [] {
  GameActivityKeyEvent e{};
  e.deviceId = -1;  // none seen yet
  e.source = kSourceKeyboard;
  return e;
}();  // device and source copied from real events
std::unordered_map<int, int> g_scanCodes;              // keyCode -> scanCode
bool g_layoutChecked = false, g_layoutOk = false;

template <class T> T at(void* p, size_t off) {
  return *reinterpret_cast<T*>(static_cast<char*>(p) + off);
}

int64_t nowNs() {
  timespec ts{};
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<int64_t>(ts.tv_sec) * 1000000000 + ts.tv_nsec;
}

// Returns the game's key callback for `app`, or null if the layout doesn't
// match what we expect. Caller holds g_gaMutex.
void* keyCallbackActivity(void* app, OnKeyFn* fn) {
  void* activity = at<void*>(app, kAppActivity);
  if (!activity || at<void*>(activity, kActivityInstance) != app) return nullptr;
  void* callbacks = at<void*>(activity, 0);
  if (!callbacks) return nullptr;
  auto down = at<OnKeyFn>(callbacks, kCallbacksOnKeyDown);
  auto up = at<OnKeyFn>(callbacks, kCallbacksOnKeyUp);
  // The glue registers one function for both.
  if (!down || down != up) return nullptr;
  *fn = down;
  return activity;
}

InputBuffer* swapHook(void* app) {
  {
    std::lock_guard<std::mutex> lock(g_gaMutex);
    OnKeyFn onKey = nullptr;
    void* activity = keyCallbackActivity(app, &onKey);
    if (!g_layoutChecked) {
      g_layoutChecked = true;
      g_layoutOk = activity != nullptr;
      api::log("GameActivity layout check: %s", g_layoutOk ? "ok" : "MISMATCH, injection off");
    }
    if (g_layoutOk && activity) {
      for (const auto& e : g_pending) onKey(activity, &e);
    }
    g_pending.clear();
  }
  InputBuffer* buf = g_origSwap(app);
  if (buf && buf->keyEvents) {
    std::lock_guard<std::mutex> lock(g_gaMutex);
    for (uint64_t i = 0; i < buf->keyEventsCount; i++) {
      const GameActivityKeyEvent& e = buf->keyEvents[i];
      g_template.deviceId = e.deviceId;
      g_template.source = e.source;
      if (e.scanCode) g_scanCodes[e.keyCode] = e.scanCode;
    }
  }
  return buf;
}

bool installGameActivity() {
  void* orig = nullptr;
  if (!hookImport("libminecraftpe.so", "android_app_swap_input_buffers",
                  reinterpret_cast<void*>(&swapHook), &orig) ||
      !orig) {
    api::log("GameActivity: could not hook android_app_swap_input_buffers");
    return false;
  }
  g_origSwap = reinterpret_cast<SwapFn>(orig);
  return true;
}

bool sendGameActivity(int vk, bool down) {
  int keyCode = androidKeyCode(vk);
  if (keyCode == 0) return false;
  std::lock_guard<std::mutex> lock(g_gaMutex);
  if (g_layoutChecked && !g_layoutOk) return false;
  GameActivityKeyEvent e = g_template;
  if (e.deviceId == -1) e.deviceId = 0;
  e.action = down ? 0 : 1;
  e.eventTime = e.downTime = nowNs();
  e.keyCode = keyCode;
  auto it = g_scanCodes.find(keyCode);
  e.scanCode = it == g_scanCodes.end() ? 0 : it->second;
  g_pending.push_back(e);
  return true;
}

// --- DirectKeyboard ---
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
  if (!g_states || !inputs || !g_controllerId) {
    if (dlsym(mc, "android_app_swap_input_buffers") && installGameActivity())
      return g_backend = Backend::GameActivity;
    return g_backend = Backend::None;
  }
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
  if (g_backend == Backend::GameActivity) return sendGameActivity(keyCode, down);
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

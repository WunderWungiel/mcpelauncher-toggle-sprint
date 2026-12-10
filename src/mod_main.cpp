// Filter-only wiring (Task 4): the keyboard callback consults SprintFilter and
// swallows events the game must not see. The swap-buffers tick reloads the
// binding from options.txt when the file changes (file I/O never happens in
// the keyboard callback).
#include <mutex>
#include <string>
#include <vector>

#include "keys.h"
#include "launcher_api.h"
#include "options_reader.h"
#include "sprint_filter.h"

namespace {
std::mutex g_mutex;
ts::SprintFilter g_filter;
ts::api::GameWindowHandle* g_window = nullptr;
std::string g_optionsPath;
long long g_mtime = -1;
unsigned g_frame = 0;

constexpr unsigned kReloadEveryFrames = 60;

std::string keysToString(const std::vector<int>& keys) {
  std::string s;
  for (int k : keys) {
    if (!s.empty()) s += ",";
    s += std::to_string(k);
  }
  return s;
}

// Returns the keys to use and logs where they came from. Caller holds no lock.
std::vector<int> loadKeys(const char* why) {
  std::vector<int> keys = ts::readSprintKeys(g_optionsPath);
  if (keys.empty()) {
    ts::api::log("%s: no sprint binding in %s; using default key %d", why,
                 g_optionsPath.c_str(), ts::kDefaultSprintKey);
  } else {
    ts::api::log("%s: sprint keys = %s", why, keysToString(keys).c_str());
  }
  return keys;
}

bool onKey(void*, int key, int action) {
  bool inGame = ts::api::isMouseLocked(g_window);
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_filter.onKey(key, static_cast<ts::KeyAction>(action), inGame) ==
         ts::Verdict::Swallow;
}

void onSwap(void*, void*, void*) {
  if (++g_frame % kReloadEveryFrames != 0) return;
  long long mtime = ts::fileMtime(g_optionsPath);
  if (mtime == g_mtime) return;
  g_mtime = mtime;
  std::vector<int> keys = loadKeys("options.txt changed");
  std::lock_guard<std::mutex> lock(g_mutex);
  g_filter.setSprintKeys(std::move(keys));
}

void onWindow(void*) {
  g_window = ts::api::primaryWindow();
  ts::api::addKeyboardCallback(g_window, nullptr, onKey);
  ts::api::addSwapBuffersCallback(nullptr, onSwap);
  ts::api::log("keyboard and swap-buffers callbacks registered");
}
}  // namespace

extern "C" {
__attribute__((visibility("default"))) void mod_preinit() {}
__attribute__((visibility("default"))) void mod_init() {
  if (!ts::api::init()) {
    ts::api::log("gamewindow API missing; mod disabled");
    return;
  }
  g_optionsPath = ts::optionsPathFromModDir(ts::api::modDirectory());
  g_mtime = ts::fileMtime(g_optionsPath);
  g_filter.setSprintKeys(loadKeys("init"));
  ts::api::addWindowCreationCallback(nullptr, onWindow);
}
}

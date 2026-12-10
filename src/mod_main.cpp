// Filter-only wiring (Task 4): the keyboard callback consults SprintFilter and
// swallows events the game must not see. The swap-buffers tick reloads the
// binding from options.txt when the file changes (file I/O never happens in
// the keyboard callback).
#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "key_injector.h"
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
std::vector<int> g_keys;  // bound sprint keys (never empty); guarded by g_mutex
std::chrono::steady_clock::time_point g_lastFail{};
bool g_failLogged = false;

constexpr unsigned kReloadEveryFrames = 60;
// Margin between the mouse locking again (a screen closed) and re-pressing the
// sprint key, so the press reaches gameplay rather than the closing screen.
constexpr long long kResumeDelayMs = 150;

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

// Caller holds g_mutex (or is single-threaded in mod_init).
void setKeys(std::vector<int> keys) {
  if (keys.empty()) keys.push_back(ts::kDefaultSprintKey);
  g_keys = keys;
  g_filter.setSprintKeys(std::move(keys));
}

bool onKey(void*, int key, int action) {
  bool inGame = ts::api::isMouseLocked(g_window);
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_filter.onKey(key, static_cast<ts::KeyAction>(action), inGame) ==
         ts::Verdict::Swallow;
}

// Every frame: let the filter tell us whether the game's view of the sprint
// key must change (menu opened/closed), and inject it. Render thread.
void syncInjection() {
  std::lock_guard<std::mutex> lock(g_mutex);
  auto now = std::chrono::steady_clock::now();
  long long nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                        now.time_since_epoch())
                        .count();
  std::optional<bool> want =
      g_filter.sync(ts::api::isMouseLocked(g_window), nowMs);
  if (!want || ts::inject::backend() == ts::inject::Backend::None) return;
  if (g_lastFail != std::chrono::steady_clock::time_point{} &&
      now - g_lastFail < std::chrono::seconds(1))
    return;
  int key = *want ? g_keys.front() : g_filter.heldKey();
  if (ts::inject::send(key, *want)) {
    g_filter.onInjected(*want);
    g_lastFail = {};
  } else {
    g_lastFail = now;
    if (!g_failLogged) {
      g_failLogged = true;
      ts::api::log("warning: key injection failed for key %d", key);
    }
  }
}

void onSwap(void*, void*, void*) {
  syncInjection();
  if (++g_frame % kReloadEveryFrames != 0) return;
  long long mtime = ts::fileMtime(g_optionsPath);
  if (mtime == g_mtime) return;
  g_mtime = mtime;
  std::vector<int> keys = loadKeys("options.txt changed");
  std::lock_guard<std::mutex> lock(g_mutex);
  setKeys(std::move(keys));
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
  setKeys(loadKeys("init"));
  g_filter.setResumeDelayMs(kResumeDelayMs);
  ts::inject::install();
  ts::api::log("backend=%s", ts::inject::backendName(ts::inject::backend()));
  ts::api::addWindowCreationCallback(nullptr, onWindow);
}
}

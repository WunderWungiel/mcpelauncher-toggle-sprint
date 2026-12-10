#include "launcher_api.h"

#include <android/log.h>
#include <dlfcn.h>
#include <cstdarg>
#include <cstdio>

extern "C" void mod_init();

namespace ts::api {
std::string modDirectory();
namespace {
void* g_gw = nullptr;
// Symbol names below follow libmcpelauncher_gamewindow's C API; each is
// resolved at runtime and logged if absent, so a name mismatch is visible.
GameWindowHandle* (*p_primary)() = nullptr;
void (*p_addKeyboard)(GameWindowHandle*, void*, KeyboardCb) = nullptr;
void (*p_addCreation)(void*, void (*)(void*)) = nullptr;
void (*p_addSwap)(void*, void (*)(void*, void*, void*)) = nullptr;
bool (*p_locked)(GameWindowHandle*) = nullptr;

template <class F> bool resolve(F& fn, const char* name) {
  fn = reinterpret_cast<F>(dlsym(g_gw, name));
  if (!fn) log("missing launcher symbol: %s", name);
  return fn != nullptr;
}
}  // namespace

void log(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  va_list ap2;
  va_copy(ap2, ap);
  __android_log_vprint(ANDROID_LOG_INFO, "ToggleSprint", fmt, ap);
  va_end(ap);
  // PROBE: also append to <modDir>/../togglesprint-probe.log (removed after Task 1).
  static std::string path = modDirectory() + "/../togglesprint-probe.log";
  if (FILE* f = std::fopen(path.c_str(), "a")) {
    std::vfprintf(f, fmt, ap2);
    std::fputc('\n', f);
    std::fclose(f);
  }
  va_end(ap2);
}

bool init() {
  g_gw = dlopen("libmcpelauncher_gamewindow.so", RTLD_LAZY | RTLD_NOLOAD);
  if (!g_gw) g_gw = dlopen("libmcpelauncher_gamewindow.so", RTLD_LAZY);
  if (!g_gw) return false;
  bool ok = true;
  ok &= resolve(p_primary, "game_window_get_primary_window");
  ok &= resolve(p_addKeyboard, "game_window_add_keyboard_callback");
  ok &= resolve(p_addCreation, "game_window_add_window_creation_callback");
  ok &= resolve(p_addSwap, "game_window_add_swap_buffers_callback");
  ok &= resolve(p_locked, "game_window_is_mouse_locked");
  return ok;
}

GameWindowHandle* primaryWindow() { return p_primary ? p_primary() : nullptr; }
void addKeyboardCallback(GameWindowHandle* w, void* u, KeyboardCb cb) { if (p_addKeyboard) p_addKeyboard(w, u, cb); }
void addWindowCreationCallback(void* u, void (*cb)(void*)) { if (p_addCreation) p_addCreation(u, cb); }
void addSwapBuffersCallback(void* u, void (*cb)(void*, void*, void*)) { if (p_addSwap) p_addSwap(u, cb); }
bool isMouseLocked(GameWindowHandle* w) { return p_locked && p_locked(w); }

void* minecraftHandle() {
  static void* h = dlopen("libminecraftpe.so", RTLD_LAZY | RTLD_NOLOAD);
  return h;
}

std::string modDirectory() {
  Dl_info info{};
  if (!dladdr(reinterpret_cast<void*>(&mod_init), &info) || !info.dli_fname) return {};
  std::string p = info.dli_fname;
  auto slash = p.rfind('/');
  return slash == std::string::npos ? std::string(".") : p.substr(0, slash);
}
}  // namespace ts::api

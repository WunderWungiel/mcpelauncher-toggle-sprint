#pragma once
#include <string>
namespace ts::api {
struct GameWindowHandle;
using KeyboardCb = bool (*)(void* user, int keyCode, int action);
bool init();                                     // dlopen libmcpelauncher_gamewindow.so; false if missing
GameWindowHandle* primaryWindow();
void addKeyboardCallback(GameWindowHandle*, void* user, KeyboardCb);
void addWindowCreationCallback(void* user, void (*cb)(void* user));
void addSwapBuffersCallback(void* user, void (*cb)(void* user, void* display, void* surface));
bool isMouseLocked(GameWindowHandle*);
void* minecraftHandle();                         // dlopen("libminecraftpe.so", 0), cached
std::string modDirectory();                      // dirname of this .so via dladdr(&mod_init)
void log(const char* fmt, ...);                  // __android_log_print(INFO, "ToggleSprint", ...)
}  // namespace ts::api

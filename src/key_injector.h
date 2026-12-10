#pragma once
namespace ts::inject {
enum class Backend { None, DirectKeyboard, GameActivity };
Backend install();                  // call from mod_init/window creation; picks a backend
Backend backend();
bool send(int keyCode, bool down);  // false if no backend / not ready
const char* backendName(Backend);
}  // namespace ts::inject

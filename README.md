# Toggle Sprint for mcpelauncher

A native mcpelauncher mod that turns Minecraft Bedrock's Sprint key into a Java-style toggle.

- Tap the Sprint key once: you keep sprinting, no need to hold it.
- Tap it again: back to normal walking.
- It uses whatever key you bound to Sprint in the game's own controls settings (default: Left Ctrl). The mod re-reads `options.txt` while you play, so rebinding in settings takes effect after you close the settings screen.
- Opening a menu (chat, inventory, pause) releases the sprint key for the game, and closing it presses the key again if the toggle is still on.

## Tested with

- Game version 1.26.70.3
- ABI `x86_64`

Other versions or ABIs are untested.

## Install

Build `libtogglesprint.so` (see below), then copy it into the launcher's `mods` folder:

| Launcher | Mods folder |
|---|---|
| Native | `~/.local/share/mcpelauncher/mods/` |
| Flatpak | `~/.var/app/io.mrarm.mcpelauncher/data/mcpelauncher/mods/` |

The mod finds `options.txt` relative to that folder, at `../games/com.mojang/minecraftpe/options.txt`. If it can't find a Sprint binding there, it falls back to Left Ctrl (key 17) and logs that.

## Build

You need the Android NDK (r26 or newer), with `ANDROID_NDK_HOME` pointing at it, and CMake 3.20 or newer.

```sh
cmake -S . -B build-x86_64 \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=x86_64 -DANDROID_PLATFORM=android-21 -DANDROID_STL=c++_shared \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-x86_64
```

Output: `build-x86_64/libtogglesprint.so`. It exports only `mod_preinit` and `mod_init`.

Keep `-DANDROID_STL=c++_shared`. The mod can push into the game's own `std::vector`, and a statically linked STL would corrupt its heap.

### Host tests

The state machine, `options.txt` parser and key map are plain C++ and have host tests:

```sh
cmake -S . -B build-host -DTOGGLESPRINT_BUILD_TESTS=ON
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

## Key injection backends

To release and re-press the sprint key around menus, the mod has to send synthetic key events to the game. At startup it picks a backend and logs one line, `backend=<name>`:

- **DirectKeyboard**: used when the game exports the `Keyboard::_states`, `_inputs` and `_gameControllerId` symbols. The mod writes key events the same way the launcher does. Chat typing, menus and Ctrl shortcuts all behave as described above.
- **None** ("filter-only"): used when those symbols are missing. The mod can still toggle sprint by filtering key events, but it can't release the key when a menu opens. While the toggle is on, typing in chat, signs or anvils may be read by the game as Ctrl shortcuts. Toggle sprint off before typing.

A GameActivity backend is not implemented, so games that only support that route run filter-only.

## Troubleshooting

Run the launcher from a terminal and look for the mod's log lines:

```sh
mcpelauncher-client ... 2>&1 | grep ToggleSprint
```

(On Android-style logging, filter on the tag `ToggleSprint`.) What to look for:

- `gamewindow API missing; mod disabled`: the launcher doesn't provide the window API the mod needs.
- `init: sprint keys = 17` or `no sprint binding in <path>; using default key 17`: which key the mod is using, and whether it found `options.txt`. If the path is wrong, check that the mod is in the `mods` folder of the install you're running.
- `backend=DirectKeyboard` or `backend=None`: see above.
- `warning: key injection failed`: the backend was picked but a send failed. Retries happen at most once per second.
- `options.txt changed: sprint keys = ...`: the mod noticed a rebind.

Only keyboard bindings are read. Mouse-button and controller bindings for Sprint are ignored, and the default key is used instead.

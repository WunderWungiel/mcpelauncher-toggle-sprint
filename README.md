# Toggle Sprint for mcpelauncher

A mod for Minecraft Bedrock on mcpelauncher that makes the Sprint key a toggle, like in Java Edition.

- Tap Sprint once to keep sprinting. Tap it again to stop.
- It uses the key you set for Sprint in the game's controls (default: Left Ctrl). If you rebind it, the change applies once you close the settings screen.
- Opening chat, inventory or the pause menu pauses sprinting. Closing the menu resumes it if the toggle is still on.

## Install

1. Build `libtogglesprint.so` (see below).
2. Copy it into the launcher's `mods` folder:

| Launcher | Mods folder |
|---|---|
| Native | `~/.local/share/mcpelauncher/mods/` |
| Flatpak | `~/.var/app/io.mrarm.mcpelauncher/data/mcpelauncher/mods/` |

3. Start the game.

Tested with game version 1.26.70.3 on `x86_64`. Other versions are untested.

## Build

You need the Android NDK (r26+), with `ANDROID_NDK_HOME` set, and CMake 3.20+.

```sh
cmake -S . -B build-x86_64 \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=x86_64 -DANDROID_PLATFORM=android-21 -DANDROID_STL=c++_shared \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-x86_64
```

The result is `build-x86_64/libtogglesprint.so`. Keep `-DANDROID_STL=c++_shared`, or the game may crash.

## Known limits

- If the mod can't send key presses to your game version (the log shows `backend=None` or `layout check: MISMATCH`), it can't pause sprinting when a menu opens. Typing in chat, signs or anvils may then trigger Ctrl shortcuts while the toggle is on, and after closing a menu you need to tap Sprint twice. Turn sprint off before typing.
- Only keyboard keys work. Mouse and controller bindings for Sprint are ignored, and Left Ctrl is used instead.

## Troubleshooting

Start the launcher from a terminal and filter its output:

```sh
mcpelauncher-client ... 2>&1 | grep ToggleSprint
```

- `init: sprint keys = 17`: the mod is working and using that key.
- `backend=GameActivity` or `backend=DirectKeyboard`: the mod can pause and resume sprinting around menus.
- `no sprint binding in <path>; using default key 17`: it couldn't find your binding. Check that the mod is in the `mods` folder of the install you're running.
- `mod disabled`: your launcher doesn't support the mod.

## Development

Run the tests on your computer (no Android NDK needed):

```sh
cmake -S . -B build-host -DTOGGLESPRINT_BUILD_TESTS=ON
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

# Toggle Sprint Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A native mcpelauncher mod (`libtogglesprint.so`) that turns Bedrock's Sprint key into a Java-style toggle, using the key bound in the game's own controls.

**Architecture:** A pure, host-testable state machine (`SprintFilter`) decides for every key event whether the game sees it. It passes the first tap's press and swallows its release, so the game thinks sprint is held. A launcher keyboard callback feeds it. An optional injector re-releases or re-presses the key when menus open or close, through whichever route the running game supports. The binding comes from `options.txt` and is reloaded when the file changes.

**Tech Stack:** C++17, Android NDK (r26+), CMake ≥ 3.20, `libmcpelauncher_gamewindow.so` API, Android liblog. Host builds use plain CTest (no third-party test framework).

**Spec:** `docs/superpowers/specs/2026-12-10-toggle-sprint-design.md`

## Global Constraints

- ABI `x86_64`, `-DANDROID_PLATFORM=android-21`, `-DANDROID_STL=c++_shared` (the injector may push into the game's `std::vector`; c++_static would corrupt its heap).
- Output: `libtogglesprint.so`. Exports exactly `mod_preinit` and `mod_init` (`extern "C"`, default visibility). Everything else uses `-fvisibility=hidden`.
- Key codes are launcher `KeyCode` = Windows VK numbers. Default Sprint key when no binding is found: `17` (LEFT_CTRL).
- `KeyAction` raw ints live in **one** place (`src/keys.h`) and must be confirmed by Task 1.
- Log tag: `"ToggleSprint"`, via `__android_log_print`.
- No code path may block in the keyboard callback (it runs under the launcher's `try_lock`; no file I/O there).
- Pure logic files (`sprint_filter.*`, `options_reader.*`) include no Android or launcher headers, so they build on the host.

## Review Focus

1. **Typing in chat/sign/anvil while armed** (Sprint on Ctrl): letters must not turn into Ctrl shortcuts. The injector releases the key when the mouse unlocks (Task 2 test `focus_lost_releases_held_key`).
2. **Ctrl+V / Ctrl+C in menus with the mod loaded and toggle off**: the sprint key must pass straight through when not in game (Task 2 test `menu_keys_pass_through_untouched`).
3. **Pressed before entering game, released after** (or the reverse): a release with no matching press must pass, and a pending swallow must not leak across a focus change (Task 2 tests `orphan_release_passes`, `focus_change_clears_pending_swallow`).
4. **Rebinding Sprint in settings mid-session**: the new key works after closing settings, and the old one becomes a normal key, even while armed (Task 3 `parses_rebound_key`, Task 2 `rebind_while_armed_keeps_armed_on_new_key`).
5. **Missing or unexpected `options.txt`** (fresh install, Flatpak path, mouse-button binding): fall back to key 17 and log it, without crashing (Task 3 `missing_file_returns_empty`, `ignores_non_keyboard_values`).

---

## File Structure

| File | Responsibility |
|---|---|
| `CMakeLists.txt` | NDK mod target + host test target (`TOGGLESPRINT_BUILD_TESTS`) |
| `src/keys.h` | `KeyAction` raw values, `kDefaultSprintKey` |
| `src/sprint_filter.h/.cpp` | Pure toggle state machine |
| `src/options_reader.h/.cpp` | Parse `options.txt` text → sprint key codes; locate the file |
| `src/launcher_api.h/.cpp` | dlopen/dlsym of gamewindow + mod API, logging helper |
| `src/key_injector.h/.cpp` | Synthetic key down/up via `Keyboard::_states` or GameActivity |
| `src/mod_main.cpp` | `mod_preinit`/`mod_init`, wiring, keyboard + per-frame callbacks |
| `tests/check.h` | ~20-line `CHECK(expr)` macro + runner |
| `tests/sprint_filter_test.cpp`, `tests/options_reader_test.cpp` | Host unit tests |
| `README.md` | Build, install, behaviour, troubleshooting |

---

### Task 1: Scaffold, build, and a probe that confirms the runtime facts

The two unverified facts here change the code: the `KeyAction` numbers and the `options.txt` line format. This task ships a throwaway "probe" mod that logs them, then pins them down.

**Files:**
- Create: `CMakeLists.txt`, `src/keys.h`, `src/launcher_api.h`, `src/launcher_api.cpp`, `src/mod_main.cpp`, `tests/check.h`, `README.md` (build section only)

**Interfaces:**
- Produces:
  - `namespace ts { enum class KeyAction : int { Press = ?, Repeat = ?, Release = ? }; constexpr int kDefaultSprintKey = 17; }` in `src/keys.h`, values filled in from the probe.
  - `src/launcher_api.h`:
    ```cpp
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
    }
    ```

- [ ] **Step 1: Write `CMakeLists.txt`.** It has two modes. When `ANDROID` is set, build `togglesprint` as a SHARED library from `src/*.cpp`, linking `log` and `dl`. Otherwise, when `TOGGLESPRINT_BUILD_TESTS=ON`, build `sprint_filter.cpp` and `options_reader.cpp` into a static lib, plus one test executable per `tests/*_test.cpp` registered with `add_test`.
- [ ] **Step 2: Implement `launcher_api.cpp` and a probe `mod_init`.** The probe registers a window-creation callback. Once the window exists, it adds a keyboard callback that logs `key=%d action=%d locked=%d` and returns `false`.
- [ ] **Step 3: Build for the device ABI.**
  Run: `cmake -S . -B build-x86_64 -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake -DANDROID_ABI=x86_64 -DANDROID_PLATFORM=android-21 -DANDROID_STL=c++_shared -DCMAKE_BUILD_TYPE=Release && cmake --build build-x86_64`
  Expected: `build-x86_64/libtogglesprint.so`. `nm -D --defined-only` on it lists `mod_init` and `mod_preinit` and no other `T` symbols of ours.
- [ ] **Step 4: Manual probe run.** Copy the `.so` to `~/.local/share/mcpelauncher/mods/` (Flatpak: `~/.var/app/io.mrarm.mcpelauncher/data/mcpelauncher/mods/`). Launch from a terminal, enter a world, then tap, hold and release Ctrl.
  Expected in the log: a press, some repeats, and a release, with three distinct `action` values. Record which is which.
- [ ] **Step 5: Record the facts.** Put the observed numbers in `KeyAction`. Run `grep -i sprint <data>/games/com.mojang/minecraftpe/options.txt` and note the exact line format in a comment at the top of `options_reader.h` (expected shape: `keyboard_type_0_key.sprint:17`). Rebind Sprint in game, grep again, and note whether the value changed. Also note the game version shown in the launcher. While in game settings, check whether Bedrock already has a built-in toggle-sprint option. If it does, stop and tell the user before continuing.
- [ ] **Step 6: Commit.** `git add -A && git commit -m "chore: scaffold NDK mod with input probe"`

---

### Task 2: `SprintFilter` state machine

**Files:**
- Create: `src/sprint_filter.h`, `src/sprint_filter.cpp`, `tests/sprint_filter_test.cpp`

**Interfaces:**
- Consumes: `ts::KeyAction` (Task 1).
- Produces:
  ```cpp
  namespace ts {
  enum class Verdict { Pass, Swallow };
  class SprintFilter {
  public:
    void setSprintKeys(std::vector<int> keys);  // empty → {kDefaultSprintKey}
    Verdict onKey(int key, KeyAction action, bool inGame);
    // Called every frame with the current mouse-lock state. Returns the
    // synthetic event the game needs now, if any: true = key-down, false = key-up.
    // Detects focus transitions itself (remembers the last inGame value).
    std::optional<bool> sync(bool inGame);
    void onInjected(bool down);   // record that a synthetic event was delivered
    bool armed() const;           // user's toggle
    bool gameHeld() const;        // what the game currently believes
    int heldKey() const;          // key code the game believes is held (valid if gameHeld)
  };
  }
  ```

State: `armed`, `gameHeld`, `heldKey`, `lastInGame` (starts false), `swallowNextRelease`, `passNextRelease`.

- [ ] **Step 1: Write the failing tests.** Each test uses keys `{17}` unless stated, and `inGame=true` unless stated.
  - `non_sprint_keys_always_pass`: `onKey(87, Press)` → `Pass`, and `onKey(87, Release)` → `Pass`. `armed()` stays false.
  - `first_tap_arms_and_holds`: Press → `Pass`, then `armed() && gameHeld()`. Release → `Swallow`, and `gameHeld()` is still true.
  - `second_tap_disarms`: after a first tap, Press → `Swallow` and `!armed()`. Release → `Pass` and `!gameHeld()`.
  - `repeat_swallowed_while_armed`: armed, then `onKey(17, Repeat)` → `Swallow`. Disarmed, then Repeat → `Pass`.
  - `menu_keys_pass_through_untouched`: with `inGame=false`, Press → `Pass` and Release → `Pass`. `armed()` doesn't change; `gameHeld()` goes true then false.
  - `orphan_release_passes`: a fresh filter's `onKey(17, Release)` → `Pass`, no crash, `!gameHeld()`.
  - `two_bound_keys_either_toggles`: keys `{17, 16}`. Tapping 16 arms with `heldKey()==16`. Tapping 17 then disarms. The game must get the release for 16, so 17's press and release are both swallowed. **Decision: when disarming with a key other than `heldKey`, `onKey` returns `Swallow` for both, and the next `sync(true)` returns `false` (inject key-up for `heldKey()`).** Assert exactly that.
  - `rebind_while_armed_keeps_armed_on_new_key`: armed on 17, then `setSprintKeys({16})`. `onKey(17, Press)` → `Pass` (now a normal key). `armed()` stays true. `onKey(16, Press)` → `Swallow` and `!armed()`. The pending release of `heldKey` 17 is reported by `sync(true)` → `false`.
  - `steady_state_sync_is_noop`: `sync(true)` once, then arm by a tap. Further `sync(true)` calls → `nullopt` (the game already holds it).
  - `focus_lost_releases_held_key`: armed in game, then `sync(false)` → `false` (key-up). After `onInjected(false)`, `!gameHeld()` and `armed()`. Another `sync(false)` → `nullopt`.
  - `focus_regained_represses_when_armed`: continuing from above, `sync(true)` → `true`. After `onInjected(true)`, `gameHeld()`.
  - `focus_change_without_toggle_is_noop`: disarmed, then `sync(false)` and `sync(true)` both → `nullopt`.
  - `focus_change_clears_pending_swallow`: `sync(true)`, then a first-tap Press. Then `sync(false)` and `onInjected(false)`. Then `onKey(17, Release, false)` → `Pass`.
  - `uninjected_request_is_repeated`: armed, then `sync(false)` → `false`, but `onInjected` is never called (no backend). The next `sync(false)` → `false` again, so the request isn't lost. (The caller rate-limits failed sends; see Task 5.)
- [ ] **Step 2: Run them and check they fail.**
  Run: `cmake -S . -B build-host -DTOGGLESPRINT_BUILD_TESTS=ON && cmake --build build-host && ctest --test-dir build-host -R sprint_filter --output-on-failure`
  Expected: compile failure (no `sprint_filter.h`).
- [ ] **Step 3: Implement `SprintFilter`** so the tests pass. `sync(inGame)`: if `inGame != lastInGame`, clear both pending-release flags and store it. Then compute the desired held state, `want = inGame && armed`. Return `nullopt` if `want == gameHeld`; otherwise return `want`. Exception: while a press/release pair is still in flight in game (a pending flag is set), return `nullopt`.
- [ ] **Step 4: Run the tests and check they pass.** Same command. Expected: `100% tests passed`.
- [ ] **Step 5: Commit.** `git commit -am "feat: toggle sprint state machine"` (add the new files first).

---

### Task 3: Read the Sprint binding from `options.txt`

**Files:**
- Create: `src/options_reader.h`, `src/options_reader.cpp`, `tests/options_reader_test.cpp`

**Interfaces:**
- Produces:
  ```cpp
  namespace ts {
  std::vector<int> parseSprintKeys(std::string_view optionsText);  // keyboard codes 1..511 only
  std::vector<int> readSprintKeys(const std::string& path);        // empty if unreadable
  std::string optionsPathFromModDir(const std::string& modDir);    // <modDir>/../games/com.mojang/minecraftpe/options.txt
  long long fileMtime(const std::string& path);                    // -1 if missing
  }
  ```

- [ ] **Step 1: Write the failing tests.** Use the line format recorded in Task 1. These assume `keyboard_type_0_key.sprint:<v>`; change the strings if Task 1 found something else.
  - `parses_default_ctrl`: the text `"gfx_fov:70\nkeyboard_type_0_key.sprint:17\nkeyboard_type_0_key.sneak:16\n"` → `{17}`.
  - `parses_rebound_key`: `"keyboard_type_0_key.sprint:82\n"` → `{82}`.
  - `parses_multiple_values`: `"keyboard_type_0_key.sprint:17,82\n"` → `{17,82}`. Bedrock may store several bindings separated by commas; this keeps the code safe whether it does or not.
  - `ignores_non_keyboard_values`: `"keyboard_type_0_key.sprint:-99\n"` → `{}`. Also `":0"` → `{}`.
  - `ignores_sneak_and_lookalikes`: `"keyboard_type_0_key.sprint_toggle:5\nkeyboard_type_1_key.sprint:20\n"` → `{}`. Only type 0 (keyboard) counts.
  - `handles_crlf`: `"keyboard_type_0_key.sprint:17\r\n"` → `{17}`.
  - `missing_file_returns_empty`: `readSprintKeys("/nonexistent/options.txt")` → `{}`.
  - `options_path_from_mod_dir`: `"/a/mcpelauncher/mods"` → `"/a/mcpelauncher/games/com.mojang/minecraftpe/options.txt"`.
- [ ] **Step 2: Run them and check they fail.** `ctest --test-dir build-host -R options_reader` → build error.
- [ ] **Step 3: Implement.** Match lines by an exact key prefix up to the `:`. Parse values with `std::from_chars`, and keep values in `1..511` (512 allows the `|256` right-side modifier codes).
- [ ] **Step 4: Run them and check they pass.** `ctest --test-dir build-host --output-on-failure` → all pass.
- [ ] **Step 5: Commit.** `git commit -m "feat: read sprint binding from options.txt"`

---

### Task 4: Wire filter-only mode into the game (first playable version)

**Files:**
- Modify: `src/mod_main.cpp` (replace the probe)

**Interfaces:**
- Consumes: `ts::api::*` (Task 1), `SprintFilter` (Task 2), `readSprintKeys`, `optionsPathFromModDir`, `fileMtime` (Task 3).

Threading: the keyboard callback runs on the launcher's window or input thread, and the swap-buffers callback runs on the render thread. Guard `SprintFilter` with a `std::mutex`. File I/O happens only in the swap-buffers tick.

- [ ] **Step 1: Implement `mod_init`.**
  1. `api::init()`. If it fails, log `"gamewindow API missing; mod disabled"` and return.
  2. Work out `optionsPath`, load the keys, and call `setSprintKeys`. Log the keys, and whether the default was used.
  3. Register a window-creation callback. In it, call `addKeyboardCallback(primaryWindow(), …)` and `addSwapBuffersCallback(…)`.
  4. The keyboard callback does `return filter.onKey(key, (KeyAction)action, api::isMouseLocked(win)) == Verdict::Swallow;`.
  5. The swap-buffers tick runs every 60 frames. If `fileMtime` changed, it re-reads the keys and calls `setSprintKeys`, then logs the new binding.
- [ ] **Step 2: Build** with the Task 1 Step 3 command. Expected: success.
- [ ] **Step 3: Manual acceptance (filter-only).** Install the mod, open a world, and check each of these:
  - Tap Ctrl and hold W: you sprint. Release W and press it again: you sprint again. Tap Ctrl: walking speed returns.
  - Walk into a wall while armed: the sprint stops, and you sprint again once you're clear.
  - Double-tap W with the mod disarmed: you still sprint (vanilla behaviour kept).
  - Rebind Sprint to R in settings and close settings: R toggles, and Ctrl does nothing special.
  - Note what happens while armed when you open chat and type `abc`. Typing may misbehave here; Task 5 fixes it. Write down whether the toggle is still armed after closing chat. That tells Task 5 whether the game clears held keys on its own.
- [ ] **Step 4: Commit.** `git commit -am "feat: toggle sprint via event filtering"`

---

### Task 5: Release on menus, re-press on return (injector)

**Files:**
- Create: `src/key_injector.h`, `src/key_injector.cpp`
- Modify: `src/mod_main.cpp`

**Interfaces:**
- Consumes: `api::minecraftHandle()`, the `mcpelauncher_hook2`/`mcpelauncher_hook2_apply` weak symbols, and `SprintFilter::sync`/`onInjected`/`heldKey`.
- Produces:
  ```cpp
  namespace ts::inject {
  enum class Backend { None, DirectKeyboard, GameActivity };
  Backend install();                  // call from mod_init; hooks GameActivity_onCreate if needed
  Backend backend();
  bool send(int keyCode, bool down);  // false if no backend / not ready
  }
  ```

The backends are listed in the same priority order the launcher uses (`window_callbacks.cpp`):

1. **DirectKeyboard.** Use this if `dlsym(mc, "_ZN8Keyboard7_statesE")`, `_ZN8Keyboard7_inputsE` and `_ZN8Keyboard17_gameControllerIdE` all resolve. Pick the `LegacyInputEvent {int event; unsigned key; int controllerId;}` layout if `bgfx_init` is absent; otherwise use `InputEvent {int event; unsigned key; int controllerId; int modShift, modCtrl, modAlt;}`. `send` does what the launcher does: it pushes `{down?1:0, key&0xff, *gameControllerId, states[16], states[17], states[18]}` and sets `states[key&0xff] = down`.
2. **GameActivity.** Hook `GameActivity_onCreate` with `mcpelauncher_hook2(mc, "GameActivity_onCreate", hook, &orig)` + `mcpelauncher_hook2_apply()`. In the hook, call `orig` first, then store the activity pointer. `send` builds a `GameActivityKeyEvent` zeroed except `deviceId=0`, `source=AINPUT_SOURCE_KEYBOARD (0x101)`, `action=AKEY_EVENT_ACTION_DOWN(0)/UP(1)` and `keyCode=` the Android code. It then calls `activity->callbacks->onKeyDown/onKeyUp`. Map VK→Android with a small table covering what Sprint can realistically be bound to: Ctrl L/R (113/114), Shift L/R (59/60), Alt L/R (57/58), A–Z (29–54), 0–9 (7–16), F1–F12 (131–142), Tab (61), CapsLock (115). Anything else gets `Backend None` for that key, and the code logs it once. Copy the `GameActivity`/`GameActivityCallbacks`/`GameActivityKeyEvent` struct layouts from the launcher's own headers (`mcpelauncher-client`, GameActivity support), not from memory.
3. **None.** Filter-only behaviour from Task 4 remains.

- [ ] **Step 1: Write the failing test for the VK→Android table.** In `tests/keymap_test.cpp`, check `androidKeyCode(17)==113`, `androidKeyCode(16)==59`, `androidKeyCode(82)==46` ('R'), `androidKeyCode(48)==7`, `androidKeyCode(112)==131`, and `androidKeyCode(999)==0`. Put `androidKeyCode` in `src/keymap.h/.cpp` (pure, host-built) and add it to the host lib.
- [ ] **Step 2: Run it and check it fails.** Then implement `keymap.cpp`, run it again, and check it passes.
- [ ] **Step 3: Implement `key_injector.cpp`.** Call `install()` in `mod_init` *before* the game thread starts (mod_init runs before JNI init, so the onCreate hook is in place in time). Log the chosen backend.
- [ ] **Step 4: Drive it from the swap-buffers tick.** Each frame, under the mutex, call `filter.sync(isMouseLocked(win))`. If that returns a value, `inject::send(value ? <first bound sprint key> : filter.heldKey(), value)`, and on success call `filter.onInjected(value)`. If the backend is `None`, skip the send. If a send fails, retry at most once per second and log once. In `onInjected(true)`, set `heldKey` to the key that was sent. **Threading note:** DirectKeyboard writes happen on the render thread, which is the game's own thread, so that's safe. For GameActivity, the launcher calls `sendKeyDown` from its input thread. Check in Step 5 whether calling from the render thread works. If it misbehaves, queue the event and flush it from the next keyboard *or* mouse-position callback, which run on the input thread.
- [ ] **Step 5: Manual acceptance.** On the Task 1 game version, check each of these:
  - Arm, open chat, type `hello`, and send it: the text arrives intact. Close chat and hold W: you're sprinting again with no extra tap.
  - Arm, open the inventory and close it: still armed.
  - Arm, press Esc, Alt-Tab away and back, then resume: still armed, and no stuck Ctrl on the desktop.
  - Arm, die, and respawn: still armed.
  - Toggle off, then press Ctrl+V in chat: it pastes.
  - Check the log for one `backend=` line and no warnings.
- [ ] **Step 6: Commit.** `git add src tests && git commit -m "feat: release/re-press sprint key across menu transitions"`

---

### Task 6: README and release build

**Files:**
- Modify: `README.md`

- [ ] **Step 1: Write the README.** Cover what it does (Java-style toggle on the in-game Sprint key), the install paths (native and Flatpak), the tested game version and ABI (from Task 1), the NDK build command, which backend was detected and what "filter-only" means for chat, and troubleshooting: run the launcher from a terminal and grep `ToggleSprint`.
- [ ] **Step 2: Do a clean rebuild and run the host tests.**
  Run: `rm -rf build-host build-x86_64`. Then run the host command from Task 2 Step 2 (with `ctest --test-dir build-host --output-on-failure`) and the NDK command from Task 1 Step 3.
  Expected: all host tests pass, and the `.so` builds without warnings at `-Wall -Wextra`.
- [ ] **Step 3: Commit.** `git commit -am "docs: install and usage"`

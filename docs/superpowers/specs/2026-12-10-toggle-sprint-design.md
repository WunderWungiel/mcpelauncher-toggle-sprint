# Toggle Sprint for mcpelauncher — Design

## Intent

Java-Edition-style "Sprint: Toggle" for Minecraft Bedrock running under
mcpelauncher (Linux). Tap the sprint key once and sprinting stays armed:
you sprint whenever you move forward, without holding anything. Tap it
again to disarm. The key is the one already bound to **Sprint** in the
game's own keyboard controls, so there is nothing new to configure.

## Goals

- Tap sprint key → armed; tap again → disarmed. Physical key release is
  ignored while armed.
- Armed state behaves like a held sprint key: stopping, hitting a wall or
  running out of hunger drops the sprint, and moving forward again resumes
  it, the same as Java.
- Uses the in-game Sprint binding read from `options.txt`, and picks up a
  rebind without restarting.
- Menus, chat and inventory work normally while armed (no stuck Ctrl
  turning typing into shortcuts), and the toggle survives leaving and
  re-entering the game view, as in Java.
- Native mod: one `.so` dropped into the launcher's `mods/` folder, x86_64.

## Non-goals

- On-screen "[Sprinting (Toggled)]" HUD text.
- Toggle sneak.
- Touch or controller input (the launcher only calls keyboard callbacks in
  keyboard-and-mouse mode).
- Sprint bound to a mouse button.
- An in-launcher settings menu.

## Anti-goals

- Never leave the game believing a key is held when the player is typing.
- Never break the key in menus (Ctrl+V paste in chat must keep working
  when Sprint is on Ctrl, the default).

## Constraints (from research)

- Mods are Android NDK shared libraries, loaded from `<data dir>/mods/`.
  The loader (`mcpelauncher-core/src/mod_loader.cpp`) calls the exported
  `extern "C" void mod_preinit()` before `libminecraftpe.so` is loaded and
  `void mod_init()` after.
- `libmcpelauncher_gamewindow.so` exposes
  `game_window_add_keyboard_callback(handle, user, bool(*)(void*, int keyCode, int action))`.
  Callbacks run inside `WindowCallbacks::onKeyboard`, before the launcher
  hands the key to the game. **Returning `true` swallows the event**: the
  game never sees it.
- `keyCode` is the launcher's `KeyCode` enum, which uses Windows
  virtual-key numbers (`LEFT_CTRL = 17`, `LEFT_SHIFT = 16`, `W = 87`).
  `KeyAction` is declared `{ PRESS, REPEAT, RELEASE }` (0, 1, 2 by order).
  A third-party mod's comments say "0 release, 1 press, 2 repeat", so the
  numbers must be confirmed at runtime.
- The launcher delivers keys to the game in one of three ways: by writing
  to the game's `Keyboard::_states`/`_inputs` (older builds that export
  those symbols), through GameActivity `onKeyDown`/`onKeyUp` (newer
  builds), or through a legacy fake-event queue.

## Approaches considered

1. **Filter only (chosen core).** Don't create key events at all. Pass the
   first press through and swallow its release, so the game keeps
   believing the key is held. On the next tap, swallow the press and pass
   the release. This works no matter how the launcher talks to the game,
   because the mod only decides which real events get through. It can't
   release or re-press the key on its own, which is what menus need.
2. **Inject synthetic events (chosen add-on, for menu transitions only).**
   Release the key in the game when the mouse unlocks (a menu or chat
   opens), and press it again when it locks. There are two ways to do it.
   One writes to `Keyboard::_states`/`_inputs` directly (needs those
   symbols, plus `c++_shared` so the mod and game share one `std::vector`).
   The other calls the GameActivity `onKeyDown`/`onKeyUp` captured by
   hooking `GameActivity_onCreate`, which is the same thing the launcher
   does. Fragility is limited to these transitions. If no route is
   available, the mod falls back to filter-only.
3. **Hook the game's sprint logic (rejected).** Needs per-version
   signature scans of a stripped binary. That's the most fragile option,
   and nothing it adds is needed.

## Left to the builder

Test framework (plain asserts are fine), log wording, the CMake layout
details.

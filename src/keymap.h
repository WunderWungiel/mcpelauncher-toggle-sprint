#pragma once
namespace ts {
// Launcher KeyCode (Windows VK numbering) -> Android AKEYCODE, mirroring
// mcpelauncher-client's mapMinecraftToAndroidKey for the keys Sprint can
// realistically be bound to. Returns 0 for anything else.
int androidKeyCode(int vk);
}  // namespace ts

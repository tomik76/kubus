# Kubus — Hundred Acre Wood (Vulkan, Linux)

A cozy 3D exploration game inspired by A.A. Milne's classic **1926 public-domain** Winnie the Pooh book, rendered with a multi-pass Vulkan NPR shader pipeline evoking **E.H. Shepard's** dip-pen ink, cross-hatching, and watercolor illustrations.

## Running on Linux
Download the `kubus-linux-x86_64` artifact from GitHub Actions, extract it, and run:

```bash
chmod +x kubus
./kubus
Runtime packages (Debian/Ubuntu/Q4OS): libvulkan1, libxcb1, libxcb-keysyms1, and a working Vulkan ICD (e.g. mesa-vulkan-drivers).
Controls
WASD / Arrow keys: Move relative to camera
Mouse drag (left button) or Q / E: Orbit camera
Space: Hop / jump
Shift: Brisk waddle
1: Full E.H. Shepard illustration (watercolor + ink + cross-hatching)
2: Sepia pen-and-ink drawing only
3: Watercolor wash only
4: Raw lit geometry
R: Reset game
Esc: Quit
Goal
Explore the rolling hills, old oak trees, tree-house door, and wooden Poohsticks footbridge to collect all 7 honey pots while dodging buzzing bee swarms.
License Note
Game code & procedural assets: original work referencing 1926 public-domain characters and pastoral themes (no Disney designs).
Vendored libraries in external/ and template files in base/ retain their respective licenses (LICENSE-willems.md).

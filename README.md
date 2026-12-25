# Crosshair \& Scratchpad Overlay

A lightweight, external **DirectX 11 + Dear ImGui** desktop overlay for custom crosshairs and quick per-session notes (IPs, callouts, crafting ratios, bug repro steps).

## Hotkeys

* **F8** — Toggle interactive/edit mode vs. click-through HUD (`WS\_EX\_TRANSPARENT`)
* **F9** — Show / hide overlay

## Setup

1. Place Dear ImGui (with `backends/imgui\_impl\_win32.\*` and `backends/imgui\_impl\_dx11.\*`) under `third\_party/imgui/`.
2. Configure and build with CMake (or drop `src/overlay\_state.h` and `src/main.cpp` into your DirectX 11 ImGui loader project).

## Notes

* Works best in **Borderless Windowed** mode (exclusive fullscreen usually suppresses external topmost windows).
* Presets live in `presets/default.json`.
* External overlay only—no DLL injection or memory reading.


# User Feedback Updates Implementation Plan

## 1. System Resources Graph Page
- **Modification**: Modify `AppSysstat` (System Monitor) to add a second page.
- **Details**:
  - Page 0: Current layout (Text-based CPU/RAM/Network/Ping).
  - Page 1: Live rolling graph (like a task manager) for CPU and RAM usage.
- **Implementation**: Add an `_idx` or `_page` state to `AppSysstat`. Toggle with the left button. Draw historical CPU/RAM lines using a ring buffer (similar to `AppGraph`).

## 2. OLED Alert / Toast Fix
- **Modification**: Modify `DisplayManager::showToast()` and `renderOled()` to ensure text wraps correctly or uses a smaller font so it fits within the 128x64 OLED display.
- **Details**: Currently, long toast messages might be overflowing `OLED_WIDTH`. I will implement a multi-line wrapping logic for the OLED toast.

## 3. Full-Screen Graph Mode
- **Modification**: Modify `AppGraph` in `apps_system.cpp`.
- **Details**: Add a `_fullScreen` boolean state. Toggle with `onButtonRight(true)` (long press right). When `_fullScreen` is true, hide the header and expand the graph axes to fill the entire 128x160 TFT screen.

## 4. Fix Settings UI Overlap
- **Modification**: Modify `AppSettings::renderTFT` in `apps_system.cpp`.
- **Details**: The text items in the settings menu are overlapping. I will increase the vertical line spacing (`y += 18` instead of `y += 12`), and adjust the scrolling logic so that the selected item stays centered without clipping into other text.

Does this align with what you have in mind? I will proceed with creating the task list and applying the patches once you confirm.

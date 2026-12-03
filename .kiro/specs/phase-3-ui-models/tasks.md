# Phase 3: UI models — Tasks

No git commands. Build only in `build/cmake`.

- [x] 1. `src/core/UiSettings.*`: keys, defaults, validation, load/save. _R3_
- [x] 2. `src/core/ViewModels.*`: records -> §5.1 shapes, confidence summary. _R1.1–R1.4_
- [x] 3. `Backend`: model properties, settings map, actions, refresh. _R1, R2, R3_
- [x] 4. `Sheep.qml` passes `store`; the three windows bind to it, persist
      toggles/sliders/name, and show empty states. _R2, R3, R4_
- [x] 5. Unit tests `tst_uisettings`, `tst_viewmodels`; QML check
      `tools/models_check.py`; keep `charm_check.py` passing. _R5_
- [x] 6. Clean build in `build/cmake`; run ctest, qmllint and the QML checks. _R5.3_
- [x] 7. Add up to 8 factual lines to `docs/KIRO_WRITEUP.md`.

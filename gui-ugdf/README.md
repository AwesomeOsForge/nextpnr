# `gui-ugdf` — Qt-Free, Python-Free UGDF / WASM Frontend for `nextpnr`

A minimal, zero-dependency, strict ISO C11 scene ABI (`ugdf_scene_abi.h` + `ugdf_scene_core.c`) designed to replace the Qt6 + Python GUI dependency (`111 MB` native binary) on both native (`cap-dawn` / `aos-wgpu`) and browser (`wasm32`) targets.

## Key Properties
- **Zero Qt6, zero Python, zero OpenGL, zero Emscripten runtime.**
- **Strict ISO C11** (`-std=c11 -O2 -Wall -Wextra -Wpedantic -Werror`).
- **Measured `wasm32` binary size:** **`1,375 B`** (`nextpnr_ugdf_scene.wasm`, zero imports).
- **Structurally immune to stale `dict::at()` crashes (`nextpnr#2070`):** snapshots carry a monotonic `generation` counter and per-item `alive` flag; all lookups validate bounds and return explicit `np_ugdf_status_t` codes instead of throwing.

## Build & Verify
```sh
# Native C11 unit test (8/8 checks)
clang -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  gui-ugdf/ugdf_scene_core.c gui-ugdf/ugdf_scene_test.c -o ugdf_scene_test
./ugdf_scene_test

# Standalone zero-import WASM32 module (1,375 B)
clang -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror --target=wasm32 -nostdlib \
  -Wl,--no-entry \
  -Wl,--export=np_ugdf_validate_buffer \
  -Wl,--export=np_ugdf_hit_test \
  -Wl,--export=np_ugdf_get_item_name \
  gui-ugdf/ugdf_scene_core.c -o nextpnr_ugdf_scene.wasm
```

## Status
- [x] `ugdf_scene_abi.h` + `ugdf_scene_core.c` (strict C11, native + `wasm32`)
- [x] `ugdf_scene_test.c` (`8/8` passing, incl. stale `clkser_D0_VCC_V` regression)
- [x] `-DBUILD_GUI_UGDF=ON` wired into root `CMakeLists.txt` (orthogonal to `BUILD_GUI`)
- [x] Zero-dep browser viewer demo (`gui-ugdf/viewer/index.html`)
- [x] Header-only C++20 exporter (`gui-ugdf/ugdf_scene_exporter.h`) for live `nextpnr::Context*` (cells, stale rows, placed nets)
- [x] `--export-ugdf <path>` CLI flag wired into `common/kernel/command.cc` behind `-DBUILD_GUI_UGDF=ON` (exports on both success and failed `pack()`)
- [ ] Next: WebGPU render pass wired to `aos-wgpu` / `cap-dawn`.

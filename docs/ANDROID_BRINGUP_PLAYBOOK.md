# Android ARM64 Bring-Up & Playability Playbook

This document defines the engineering execution plan for taking the native ARM64 Android port from graphics device initialization through first presented frame (`Present()`), interactive main menu, skirmish gameplay, and mobile performance optimization.

All items in this file are game-independent engineering procedures. Game binaries, IDA exports, lifted sources, private commit SHAs, private object caches, symbol maps, and device diagnostic reports remain strictly in the authorized private repository (`AoE2HDFiles`) per `AGENTS.md`.

---

## 1. Non-Negotiable Guardrails

1. **Public/private boundary (`AGENTS.md`):**
   - Never commit or upload game binaries, IDA/Ghidra exports, lifted C/C++, private object caches, runtime symbol maps, or game-derived device reports to this public repository, public `actions/cache`, public artifacts, or public CI logs.
2. **License compatibility:**
   - This repository and its runtime dependencies use permissive **MIT / zlib** licenses (`eendor/battle-realms-recomp` MIT, `icculus/mojoshader` zlib, `FNA-XNA/FNA3D` zlib).
   - **GPL-3.0** projects (such as `blackorange-sketch/RA3-Native`, `Plastiquewind/android-win32-d3d9-host`, `phys-winner/pc_decomp_homm5`, `hedge-dev/UnleashedRecomp`) may be studied for high-level architecture and CI/tooling ideas only; **never copy GPL-3.0 source code** into this codebase or its private runtime templates.
3. **Explicit semantics:**
   - Never fake success or silently ignore unsupported Win32, COM, D3D9, D3DX9, or FX9 paths. Every unimplemented or failing path must return an explicit failure code and emit a bounded diagnostic log.
4. **Evidence discipline:**
   - Record every technical claim with an evidence level (`source-observed`, `independently tested`, `inferred`, `proposed`, or `unknown`), exact source revision, live CI run ID (when applicable), and the next concrete acceptance check.

---

## 2. Phase 1 — Static Runtime & Pre-Frame-1 Audit

Before dispatching another device APK when startup stalls after D3D9 device creation, effect parsing, and texture loading:

1. **D3DX9 texture loader contract (`D3DXCreateTextureFromFileEx*`):**
   - Verify `pSrcInfo` (`D3DXIMAGE_INFO`, 28 bytes on x86) is populated accurately in guest memory when non-null: `Width`, `Height`, `Depth` (`1`), `MipLevels`, `Format`, `ResourceType` (`D3DRTYPE_TEXTURE = 3`), and `ImageFileFormat`.
   - Verify `D3DX_DEFAULT` (`0xffffffff`) width/height and `D3DPOOL_SYSTEMMEM` (`2`) textures create surfaces with valid non-zero dimensions and row pitch on subsequent `GetLevelDesc` and `LockRect` calls.
2. **FX9 / MojoShader effect runtime & GL thread ownership:**
   - In the pinned `eendor/battle-realms-recomp` runtime (`gles_platform.c`), the `EGLContext` is bound exclusively to the `br-gles` worker thread.
   - Verify every GLES3 call (`glCreateShader`, `glCompileShader`, `glLinkProgram`, uniform/attribute queries, and effect draw state updates) executes on `br-gles` via `gles_run()` / `gles_post()` and never directly on the guest thread.
   - Verify no nested locking across `submit_lock`, `g_com_lock`, and `g_import_lock`.
3. **Static control-flow check in private IDA export:**
   - Inspect the private export immediately following the last confirmed texture/effect call site to identify the next expected guest subsystem calls (e.g., `LockRect` copy, worker thread + `WaitForSingleObject`, audio/video initialization, Win32 message loop, or `ID3DXEffect` technique/pass calls).

---

## 3. Phase 2 — Universal Pre-Frame-1 Stall Watchdog (Zero Blind Cycles)

Count-based snapshots (e.g., every `N` guest entries or power-of-4 import milestones) catch multi-function guest loops, **but cannot fire** if the guest thread is blocked inside a Win32/COM/GL host call (0 new entries) or spinning in a single leaf function with no `call` instructions. Additionally, the upstream freeze watchdog in `recomp_diag.c` only starts *after* Frame #1 is recorded.

To eliminate blind device runs permanently:

1. **Start a wall-clock pre-Frame-1 watchdog thread inside `recomp_boot()`:**
   - If `0` frames have been presented at `t = +3s` and `t = +6s`, write a bounded report to **both** Android logcat and a persistent file in the app's runtime directory (e.g., `aoe2hd-runtime/boot-stall.txt`) so 400-line logcat truncation cannot drop it.
2. **Required fields in the bounded stall report:**
   - Startup `trace-enabled` marker, `source_sha`, and `private_integration_sha` (persisted at boot start so early milestone logs cannot evict them).
   - `g_import_count` and `g_trace_total` at `t = +3s` vs `t = +6s` (immediately distinguishes host-blocked vs. leaf-function spin vs. slow progress).
   - Any currently in-flight `PendingImport` (`returned == 0`) with import name, guest return site, and raw stack args.
   - Last 16 significant imports (including `COM_METHOD` calls on `ID3DXEffect`, `Device`, `Texture`, and `Surface`) and last 24 guest PCs in `g_trace`.
3. **Private runtime symbol map (`llvm-nm` pattern):**
   - During private APK packaging, generate a runtime symbol list (`runtime-symbols.txt`) from the built ARM64 `.so` using `llvm-nm` and store it **only** in the private diagnostic release so any native/host stall address resolves immediately.

---

## 4. Phase 3 — Fast-Iteration CI & Host Verification

Adopt the fast-iteration engineering patterns proven by `eendor/battle-realms-recomp` and `RA3-Native` while strictly preserving `AoE2HD`'s private-storage rules:

1. **Host & Mesa surfaceless GLES3 verification before APK builds:**
   - Extend the existing `ENABLE_RUNTIME_FIXTURES` pattern (`EGL_PLATFORM=surfaceless;LIBGL_ALWAYS_SOFTWARE=1` in `CMakeLists.txt`) to validate synthetic FX9 effect parsing, GLSL ES 3 compilation/linking, uniform binding, and D3DX9 texture contracts in seconds on Linux before dispatching an Android APK build.
2. **Incremental private object reuse:**
   - Keep `librecomp.a` and validated ARM64 guest object candidates cached exclusively in **private `AoE2HDFiles` releases** so runtime-only edits never re-lift or recompile unchanged guest translation units.
3. **Linux runner evaluation (post-M1):**
   - Once M1 (First `Present()`) is achieved, evaluate migrating the archive/APK build job from `windows-2022` to `ubuntu-latest` (preinstalled Android NDK + Ninja + faster Linux filesystem I/O) to cut runtime-only APK cycles from ~15 minutes to ~2–4 minutes — keeping all game inputs, lifted code, object caches, and symbol maps strictly in private releases (never public `actions/cache`).

---

## 5. Playability Milestones (Execute in Order)

| Milestone | Target | Device Acceptance Check |
| :--- | :--- | :--- |
| **M1: First Frame** | Unblock pre-Frame-1 stall after D3D9/FX9/texture init | Device log confirms `Present()` > 0, non-black frame rendered, and valid frame metrics written. |
| **M2: Main Menu** | Interactive menu UI and focus/resume stability | UI overlay effect renders legibly; fonts, touch/mouse cursor, and background/foreground resume work (cherry-pick MIT fixes from `eendor/battle-realms-recomp` `e8f5ca6` and `WM_ACTIVATEAPP` deduplication in `win32_user32.c` if needed). |
| **M3: Standard Skirmish** | Full in-game loop on Android ARM64 | Terrain and sprite FX9 effects render; DirectSound audio plays without stalling; touch pan/select/order input and save/load succeed. |
| **M4: Performance Pass** | Smooth mobile frame pacing | Cherry-pick MIT optimizations from `eendor/battle-realms-recomp` `v0.11.32` (lock-free `com.c` chunk table, D3D9/GLES3 upload optimizations) and verify improved FPS / P95 frame time on the same device and scene. |

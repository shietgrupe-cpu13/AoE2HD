# AoE II HD native recompilation

A native ARM64 Android recompilation of Age of Empires II HD, intended to preserve the original Genie Engine and game logic without Wine or Box64.

This public repository holds game-independent runtime, renderer, and synthetic-test sources. Its Android build workflow calls a reusable workflow stored in `AoE2HDFiles`, so GitHub assigns the hosted runner and compute to this public repository while the reusable workflow fetches the authorized executable and IDA export from the private repository. The game files and all lifted code, analysis reports, native archives, APKs, and restricted diagnostics remain in the private repository; they are not stored in public caches, artifacts, logs, summaries, or releases. The public caller requires the `AOE2_PRIVATE_REPO_TOKEN` Actions secret, scoped to `AoE2HDFiles` only.

The renderer includes a small Direct3D shader bytecode to GLSL ES 3 translation adapter backed by MojoShader at pinned commit `d4b40d87737d770fd62f256f9e718a65d223504f`. This translates individual shader programs; it does not implement D3DX effect semantics, validate Android driver compilation, or establish visual correctness. See `LICENSES/MojoShader-zlib.txt` for its notice. Game shader corpus checks remain private.

## Current stage

Private PE/IDA analysis is complete. The project has a small asset-free graphics core with YV12-to-RGBA conversion, native CTest fixtures, and an Android ARM64 CMake target. The x86 lifter, Windows compatibility runtime, D3D9 shader/effect execution, game startup, gameplay, and performance work remain in progress. No proprietary game input or generated code belongs in this tree or its public CI.

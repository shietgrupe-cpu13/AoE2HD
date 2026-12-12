# AoE II HD native recompilation

A native ARM64 Android recompilation of Age of Empires II HD, intended to preserve the original Genie Engine and game logic without Wine or Box64.

This public repository holds game-independent runtime, renderer, and synthetic-test sources. `aoe2-game-build.yml` runs the game-dependent stages on GitHub's hosted runner through the public repository, following the RA3-Native pattern. It fetches only the authorized executable, IDA export, and integration scripts from `AoE2HDFiles` using the `AOE2_PRIVATE_REPO_TOKEN` Actions secret. The game files and all lifted code, analysis reports, native archives, APKs, and restricted diagnostics stay in the private repository; they are not stored in public caches, artifacts, logs, summaries, or releases.

The renderer includes a small Direct3D shader bytecode to GLSL ES 3 translation adapter backed by MojoShader at pinned commit `d4b40d87737d770fd62f256f9e718a65d223504f`. This translates individual shader programs; it does not implement D3DX effect semantics, validate Android driver compilation, or establish visual correctness. See `LICENSES/MojoShader-zlib.txt` for its notice. Game shader corpus checks remain private.

The public runtime also has an IPv4 multicast LAN beacon codec/socket for session discovery. It carries no Steam identity or entitlement claim and is not wired to AoE2HD lobby APIs or game packet transport. See [`docs/goldberg-android-lan.md`](docs/goldberg-android-lan.md) for the pinned Goldberg/Eendor source audit and current limits.

## Current stage

Private PE/IDA analysis is complete. The project has a small asset-free graphics core with YV12-to-RGBA conversion, native CTest fixtures, and an Android ARM64 CMake target. The x86 lifter, Windows compatibility runtime, D3D9 shader/effect execution, game startup, authenticated lobby integration, gameplay, and performance work remain in progress. The LAN beacon has codec fixtures but still needs a two-device multicast test. No proprietary game input or generated code belongs in this tree or its public CI.

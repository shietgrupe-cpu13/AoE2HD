# AoE II HD native recompilation

A native ARM64 Android recompilation of Age of Empires II HD, intended to preserve the original Genie Engine and game logic without Wine or Box64.

This source worktree is intended for public, game-independent tooling and synthetic fixtures. Game inputs, lifted code, analysis databases, profiles, and builds containing those materials belong in a separate authorized private workspace. Do not place them in this repository or expose them to public CI.

The renderer includes a small Direct3D shader bytecode to GLSL ES 3 translation adapter backed by MojoShader at pinned commit `d4b40d87737d770fd62f256f9e718a65d223504f`. This translates individual shader programs; it does not implement D3DX effect semantics, validate Android driver compilation, or establish visual correctness. See `LICENSES/MojoShader-zlib.txt` for its notice. Game shader corpus checks remain private.

## Current stage

Private PE/IDA analysis is complete. The project has a small asset-free graphics core with YV12-to-RGBA conversion, native CTest fixtures, and an Android ARM64 CMake target. The x86 lifter, Windows compatibility runtime, D3D9 shader/effect execution, game startup, gameplay, and performance work remain in progress. No proprietary game input or generated code belongs in this tree or its public CI.

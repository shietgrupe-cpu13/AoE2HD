# AoE II HD native recompilation

A native ARM64 Android recompilation of Age of Empires II HD, intended to preserve the original Genie Engine and game logic without Wine or Box64.

This source worktree is intended for public, game-independent tooling and synthetic fixtures. Game inputs, lifted code, analysis databases, profiles, and builds containing those materials belong in a separate authorized private workspace. Do not place them in this repository or expose them to public CI.

## Current stage

Private PE/IDA analysis is complete. The project has a small asset-free graphics core with YV12-to-RGBA conversion, native CTest fixtures, and an Android ARM64 CMake target. The x86 lifter, Windows compatibility runtime, D3D9 shader/effect execution, game startup, gameplay, and performance work remain in progress. No proprietary game input or generated code belongs in this tree or its public CI.

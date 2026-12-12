# Agent instructions

- Preserve the user's original game installation; treat it as read-only input.
- Keep target binaries, IDA/Ghidra databases, generated/lifted code, profiles, and game-derived build reports in the authorized private repository. The public repository may call its private reusable workflow to run game-dependent work on a public GitHub-hosted runner, but those inputs and intermediate outputs must stay in the ephemeral runner workspace and private repository only; never place them in this public worktree, public caches, public artifacts, release assets, summaries, or logs.
- Before committing or uploading, inspect the staged files and package inputs for game-derived data, credentials, and private material. Do not create or publish remote repositories/releases unless explicitly authorized.
- Keep x86 semantics, imports, ABI, unsupported paths, and graphics failures explicit; never fake success or bypass DRM/authentication.
- Record technical claims with evidence level (source-observed, author-reported, independently tested, inferred, proposed, or unknown), source revision, and scope. Do not report gameplay/performance as achieved without device evidence.
- Prefer existing compatible implementations and inspect licenses/third-party notices before reuse. Retain required notices.
- Keep handoffs concise and include the next acceptance check and any live job identity.

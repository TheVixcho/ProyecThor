# Contributing to ProyecThor

Thank you for your interest in contributing to **ProyecThor**! To maintain live-production stability, architectural clarity, and native performance, all contributions follow a structured workflow.

---

## 1. Before You Start

1. **Discuss First on Discord**: Before implementing a major feature, UI change, or refactor, join our development community on [Discord](https://discord.gg/QJ6wGHQjs6) and share your proposal.
2. **Review the Code Map**: Read [`AGENTS.md`](./AGENTS.md) for the code map (C++ core, `libmpv` media engine and the **Slint** UI in `src/ui_slint`) and the branch rules.
3. **Check Third-Party Licenses**: Review [`THIRD-PARTY-NOTICES.md`](./THIRD-PARTY-NOTICES.md) and [`docs/THIRD_PARTY_LICENSES.md`](./docs/THIRD_PARTY_LICENSES.md) if your changes introduce or modify external dependencies.

---

## 2. Branches

| Branch | Purpose | CI on push |
| :--- | :--- | :--- |
| `main` | Stable releases only. Changes arrive through PRs from `beta`. | Publishes a stable release `vX.Y.Z`. |
| `beta` | Day-to-day development. **Open your PRs against `beta`.** | Publishes a pre-release `vX.Y.Z-beta.N`. |
| `experimental` | Prototypes and large refactors that may break things. | Builds all platforms, never publishes. |
| `web` | Project website (Vite + GitHub Pages), independent history. | Deploys the website. |

---

## 3. Pull Request Guidelines (English Required)

To keep the repository accessible to all contributors worldwide:

- **Language**: All Pull Request titles, descriptions, commit messages, and code review discussions **must be written in English**.
- **Scope**: Keep PRs focused on a single feature, fix, or improvement. Avoid unrelated formatting or file changes.
- **Describe Clearly**: Include what changed, why it was needed, how it was tested (OS, GPU, Slint/libmpv behavior), and screenshots/videos for UI changes.
- **No Unreviewed AI Slop**: Read [`docs/AI_POLICY.md`](./docs/AI_POLICY.md). Human-led architecture and real-hardware testing are mandatory.

---

## 4. Local Build & Verification

Ensure the project builds cleanly without errors and runs reliably before opening a Pull Request:

```bash
# Linux (Arch / CachyOS / Ubuntu / Debian)
cmake -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build-linux

# Windows (MSVC / Visual Studio 2022)
cmake -B build-win -G "Visual Studio 17 2022" -A x64
cmake --build build-win --config Release
```

For the `ProyecThor` UI target, ensure `PROYECTHOR_BUILD_SLINT=ON` (enabled by default) and the Slint C++ SDK is present in `src/vendor/sdk/`.

---

## 5. License

By contributing to ProyecThor, you agree that your contributions will be licensed under the **MIT License** (see [`LICENSE`](./LICENSE)).

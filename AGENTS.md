## Agent skills

### Issue tracker

Tickets live as local markdown files under `docs/tickets/<feature>/`. See `docs/agents/issue-tracker.md`.

### Triage labels

Default labels (needs-triage, needs-info, ready-for-agent, ready-for-human, wontfix), recorded as a `Status:` line in each ticket file. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: root `GLOSSARY.md` + `docs/adr/`, created lazily. See `docs/agents/domain.md`.

## Conventions

These are easy to reverse, so they aren't ADRs. The hard-to-reverse decisions are in `docs/adr/`.

- **Speak of "the disk image", not where it comes from.** Docs, comments, tickets, file names and commit subjects say the port needs the game's disk image and stop there. They don't say how to obtain one, which version it is, who made it, or how one copy differs from another. The Atari's own ROM is "the system ROM", in the same way. Hatari is named as the reference tool, and its machine name (`ste`) names a machine, never something to get.
- **No local paths in code or docs.** They go in `mise.local.toml`.
- **A disk image is accepted by the SHA-256 of its unpacked main program**, whatever the file is named. The reader takes `.stx` only, until another format is asked for.
- **No Python.** Tools are C in the CMake build, or shell in `mise.toml` tasks. Scripts that run inside a host tool are in that tool's language: Java for Ghidra, debugger commands for Hatari.
- **mise runs everything, hk runs the git hooks.** Tool versions are pinned in `mise.toml`. Machine-local settings go in the gitignored `mise.local.toml`: `RODLAND_DISK` (required), `HATARI_BIN` (default `hatari`), `TOS_ROM` (default: the one that comes with Hatari), `GHIDRA_HOME` and `JAVA_HOME`.
- **Release is the default build type**, set in `CMakeLists.txt` and not in `mise.toml`, so a plain `cmake -B build` has it too. Release adds `-DNDEBUG`, so every test file `#undef`s it before `<assert.h>`.
- **Dependencies come through FetchContent.** Pin each one to an exact tag, or to a commit hash where there's no tag, with the archive's `URL_HASH`. Add one only when it's first needed. One that release builds include also goes in `THIRD-PARTY-NOTICES.txt`.
- **Names live in `re/symbols.txt`** (address, name, kind). It's the single source of truth and round-trips with Ghidra. A rename counts only once it's exported back. A routine that's also in the Amiga version has the Amiga port's name.
- **Copy code from the other ports where it fits**, and don't share it as a library. Gameplay comes from `rodland-amiga`, routine by routine, because the two versions are mostly the same program. The hybrid, the time model, parity and the shell come from `rodland-arcade`. The repo's skeleton comes from `rodland-spectrum`.

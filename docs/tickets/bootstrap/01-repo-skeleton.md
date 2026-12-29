# 01: Repo skeleton

Status: ready-for-human

**What to build:** A fresh clone builds and tests with one command on macOS, Linux and Windows, and commits are checked by git hooks. There's no game code yet.

- `.gitignore` **comes first, before any game file is copied into the folder.** It covers `rom/`, `out/`, `work/`, `build/`, `mise.local.toml`, `.DS_Store`, `.claude/`, `.reva/`, `*.log` except `tests/fixtures/*.log`, and game bytes wherever they land: `*.stx`, `*.st`, `*.msa`, `*.img`, `*.wd1772`, `*.sav`, `*.zip`, `*.bin`, `*.rom`.
- Adapt from the Spectrum port: `mise.toml` (tools, `build`, `test`, `play`), `hk.pkl`, `_typos.toml`, `.clang-format`, `.mcp.json`, `LICENSE.md`, `THIRD-PARTY-NOTICES.txt` and `.github/workflows/ci.yml`. Same tool versions, same three systems, same Linux packages, actions pinned by commit hash. No `release.yml`. `_typos.toml` has to allow `sav`, the file extension above.
- `CMakeLists.txt` with SDL3 through FetchContent, the Spectrum port's flags and static MSVC runtime, and Release as the default. A `rodland` executable opens an empty window, and quits on Escape or on closing it.
- One trivial C test run by ctest.
- `README.md` gets the parts on building and on `mise.local.toml`, and links to the licence files.
- The names are `rodland-atari` for the settings folder, and `Rod-Land` for the macOS app, with a bundle identifier of its own.

The developer runs every git command, `git init` and `hk install --mise` included. Hand over the commands and a commit subject.

**Blocked by:** None (can start immediately).

- [x] `mise run build && mise run test` passes from an empty `build/`.
- [x] `hk run pre-commit --all` passes, and a misformatted C file makes it fail.
- [x] `mise run play` opens the empty window, and Escape closes it.
- [x] `git status` shows nothing from `rom/`, `out/`, `work/` or `build/`, and no file with one of the extensions above.
- [ ] CI is green on all three systems (needs the repo on GitHub).

## Comments

**2026-12-29, implementation:** Everything but CI is checked on macOS: the tests from an empty `build/`, a Debug build as in CI, and the window, which quits on Escape and on its close button. The hooks were run with `--stash none`. The settings folder's name isn't in the code yet, because nothing is saved before ticket 07. Still to do by hand:

- put the repo on GitHub, so CI can run. Windows and Linux haven't been built yet;
- `hk install --mise`, once per clone, to set up the hooks.

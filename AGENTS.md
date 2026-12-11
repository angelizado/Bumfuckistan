# Shared agent instructions

Rules for this Skate 3 Community Edition repository. Read `PROJECT_MEMORY.md` and `HANDOFF.md` before substantive work (Claude: via
`CLAUDE.md`). The user's current instructions take precedence. Trimmed 2026-11-29; old wording: `git show 8c13399c:AGENTS.md` (footnotes).

## Rules every session must follow

- **The online release key is never in the repo and never printed** (no message, log, commit or note). It lives in the ignored
  `local/online` or `private/online` (or `-DSKATE3_ONLINE_KEY_DIR`); only the derived secret goes into the exe. `research/ONLINE.md`.
- **Push only on the user's word, never force.** Do not commit, push or publish unless asked. New work goes on its own local branch
  (worktree); merge into `main` only after the user confirms. Before a push: fetch, merge, check for secrets.
- **Retail game files are read at run time, never converted.** Read assets straight from the retail `.big` archives (and retail audio /
  movie files); no extract / convert / bake step whose output the game then loads. Caches the game builds itself at run time are fine.
  Only exception: the PlayStation button art (`assets/art/ps3_buttons`, on the user's word, 2026-11-28). Never commit or ship retail
  assets, disassembly or IDA databases (ignored `research/private/`). Converted inputs still left: `research/RETAIL_DIRECT.md`.
- **Hidden / automated test runs use `--hidden --mute-audio`** (the user games and records on this PC). `--hidden` also turns real gamepads
  off; `--hidden-audio` / `--hidden-controller` only for audio / input work (audio checks: `--audio-out null` or `wav:<path>`). Builds the
  USER launches have sound: a `.TESTING_BUILDS\<name>.bat` launcher never passes `--mute-audio`.
- **Shared `HANDOFF.md`**: one root file for every agent, format in its preamble. New entry at the top (CAPS heading line, then bullets) after
  each milestone, before stopping or handing off, and before context runs out; include unfinished edits and failed checks. Keep an entry in
  full only while it is current, then cut it to a footnote with its commit and line range. Leave other sessions' entries alone; when `main`
  moves, merge it in and keep their new entries. Preferences go in `PROJECT_MEMORY.md`, proof in `research/` (link, do not copy).
- At startup check Git status, branch, HEAD and the relevant files; a handoff is a checkpoint, not permission to discard changes or proof an
  old binary is current. On another machine resolve paths locally (no historical G:/F: paths).

## Absolute priority: retail parity (core rule for every agent plugin, user 2026-12-11)

The goal is accurate Skate 3 retail behaviour, not the smallest or simplest implementation. No plugin or mode (ponytail's minimalism, "be
lazy", "smallest change" and the like) may ever compromise physics accuracy, animation blending and transitions, collision behaviour,
renderer accuracy, audio synchronisation, mission logic, asset loading and memory management, or existing functionality.

1. Investigate root causes before modifying code.
2. Understand the existing architecture and its callers.
3. Reuse existing systems where appropriate.
4. Never replace accurate behaviour with approximations.
5. Never remove edge-case handling to reduce code.
6. Do not simplify complex systems without proving behavioural equivalence.
7. Add regression tests for significant changes.
8. Build and validate after modifications.
9. Report any untested behaviour honestly.

Smaller code is not automatically better. Correctness, stability and retail parity always win.

## Project rules

- **Build from the user's own game:** buildable from a user-supplied Skate 3 ISO or `default.xex` (+ TU3 update). Prefer retail values
  (`db.big`, archives, the TU3 image) over typed constants; anything not yet retail-based is PROVISIONAL and listed with its producer in
  `tools/installer_manifest.json`. IDA, Rust references and captures are research aids; the build never needs them.
- **A fresh clone plus the player's own game files is all a developer needs.** Game files live in the ignored `skate 3 files/`
  (`SETUP.cmd`); your own machine's files (saves, profile, keys, caches) in the ignored `local/`. No new reads of `private/`, sibling
  folders or absolute paths (ctest `no_new_private_reads`, `tools/setup/private_reads_allowlist.txt`). `research/DEV_SETUP.md`.
- Target: native C++ Skate 3 Xbox 360 TU3, Easy mode; physics and feel first. Consult existing implementations before inventing. Skate 1
  source, Skate 2 Rust, Skate 3 Rust and ReXGlue are references: verify against Skate 3 evidence, never assume Xbox hardware parity.
- Preserve instruction / iteration / tie order and numerical backends. No guessed constants, clamps or fallbacks; provisional playtest guards
  stay marked. Tag evidence RECOVERED, INFERRED or PROVISIONAL; keep the base-XEX / TU3 identity / signature warning visible.
- Do not modify either Rust reference without explicit instruction; keep attribution / license notices. Do not touch RPCS3 files, settings,
  processes or assets. Preserve other contributors' edits; coordinate shared interfaces and CMake.
- Record the exact build directory, configuration, command and result of every check; tell a fresh build from old binaries; never silently
  omit optional generated-builder tests.
- Test builds: `.TESTING_BUILDS\builds\<name>` + a `.TESTING_BUILDS\<name>.bat` launcher; all share `.TESTING_BUILDS\config.ini`; flags go after `--config`.
- Typed text: only `assets::TextEntryPopup` + `assets::TextEdit` (`PROJECT_MEMORY.md` "Text entry"). Open files through `skate3::io`
  (`platform/include/skate3/io/long_path.hpp`; `research/LONG_PATHS.md`).
- Confirmation menus (user, 2026-12-01: "any confirmation menus should be immidiatly interactable"): a Yes / No (or any choice) popup takes
  A / B / up / down from the frame it opens, never only after its intro animation. Use `assets::ChoicePopup` (it does this) or set
  `waits_for_intro_ = false` and keep the shown highlight in step with the option (`PROJECT_MEMORY.md` "Confirmation menus").

## Footnotes: older wording at 8c13399c:AGENTS.md (`git show 8c13399c:AGENTS.md | sed -n '<from>,<to>p'`)

- Continuity / v1 headings / startup checks L7-22; BUILD FROM THE USER'S OWN GAME in full (user requirement 2026-11-03) L26-40
- Fresh clone plus own game files, in full (user rule 2026-11-17) L53-62; test runs silent, sound in the user's builds (user rule 2026-11-17) L74-80
- Test builds folder and controllers off in test runs L81-86; typed text framework (user rule 2026-11-12) L87-91
- Never convert game files, in full L93-97; long paths, in full L98-104

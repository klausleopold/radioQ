# Q-app design review — next release

Tracking the original RQ-01–35 findings. The purpose is better everyday radio
operation, not a task-manager clone. Linux remains the supported platform.

| ID | Implementation / disposition |
|---|---|
| RQ-01 | Configurable F6 / Shift+F6 area navigation. |
| RQ-02 | Favorite shortcut acts on selected station in the list, playing station in the player controls. |
| RQ-03 | Selection tracked by station ID; station-list notifications separated from playback. |
| RQ-04 | Contextual search scope, Escape clears and cancels obsolete requests. |
| RQ-05 | Session undo/redo for saved stations and artwork, not playback or settings. |
| RQ-06 | Configurable actions incl. details, context menu, work areas and undo; Delete disables, reset all restores defaults. |
| RQ-07 | Help generated from shortcut registry. |
| RQ-08 | Keyboard/right-click station actions, including copying the stream URL. |
| RQ-09 | Drag insertion marker; Escape cancels without writing. |
| RQ-10 | New default Ctrl+N; retain saved bindings. |
| RQ-11 | Lucide action icons; textual disclosure markers remain on picker labels. |
| RQ-12 | Bundled shared Suite.js and SuiteIcon.qml; additional radio-specific Lucide SVGs. |
| RQ-13 | Compact 44px header with mark and actions; brand text hides in narrow windows to prioritize stations. |
| RQ-14 | Suite sizing and semantic colors, with native Omarchy/system palette retained as a deliberate exception. |
| RQ-15 | Consistent stars for favorites, filled for saved state. |
| RQ-16 | Keep comfortable station row height and artwork readability rather than force density. |
| RQ-17 | Distinct playback and search status. Live radio pause/resume returns to live edge. |
| RQ-18 | Add/edit dialog validation with visible errors; storage errors surfaced. |
| RQ-19 | Cancellable logo searches with progress and empty/error feedback. |
| RQ-20 | Native image file picker. |
| RQ-21 | Edit saved station name, URL and website; active playback snapshot is not interrupted. |
| RQ-22 | Previous/next and mute in player controls, existing MPRIS support retained. |
| RQ-23 | DE country names from CLDR 48; translated genre labels; original directory tags retained. |
| RQ-24 | CLI status/list/add/play/pause/resume/stop/next/previous/favorite/volume. |
| RQ-25 | Local GUI owner with shared CLI commands, independent foreground URL playback retained. |
| RQ-26 | Versioned JSON envelope via --json and documented errors; legacy array format remains. |
| RQ-27 | Directory station UUID and local station UUID; legacy URL fallback until edited. |
| RQ-28 | Explicit absolute --profile isolates settings/data/cache and host media integration. |
| RQ-29 | Per-profile owner lock for GUI and CLI writes, local user-only socket. |
| RQ-30 | JSON favorites export and merge import; no automatic overwrite. Covers/settings are not included. |
| RQ-31 | Avoid broad list resets on playback events; write changed settings only. Performance measurement still required before claiming resource savings. |
| RQ-32 | Native Qt core and Linux-only MPRIS separation; no macOS support claim. |
| RQ-33 | DE/EN, light/dark, normal/minimum and fractional-scale rendering validation. |
| RQ-34 | Real CLI process roundtrip, owner lock, restart and profile separation in CTest. |
| RQ-35 | Shared components and command/profile code separated; extract more complex QML incrementally rather than restructure all views at once. |

## Release acceptance

- Preserve existing settings, favorites, recent history, cover overrides, theme and shortcuts.
- No productive profile used for automated inputs or screenshots.
- Build, tests, rendered checks and package staging reported separately.
- Release publishing requires separate approval.

## Verification (2026-12-08)

- Linux/Arch aarch64, Qt 6.12.1: isolated `bin/test` passed all four CTest targets (UI/backend, MPRIS, CLI integration and icon install). Keyboard regression includes F6/Shift+F6, Enter/Escape and search clearing. CLI test covers owner routing, duplicate GUI exclusion, invalid input, import/export, restart persistence and profile separation.
- Rendered and visually inspected 24 synthetic favorites views: EN/DE × light/dark × 520×320/820×460 × scale 1/1.25/1.5, offscreen software Qt. Corrected clipped fallback logos and repeated the matrix without QML warnings. Existing UI tests also exercise sidebar and dialogs at compact sizes. Native GPU/compositor rendering and live third-party streams were not part of this isolated check.
- Staged CMake installation verified executable, desktop entry, icon and all three license files; no productive installation.
- RQ-35: extracted the reusable station-logo component; broader view/settings extraction remains incremental to avoid unnecessary churn. RQ-32: MPRIS source/linking and startup are now conditional on Linux; macOS build/runtime remains unverified. RQ-31: no numerical performance improvement claimed without benchmarking.
- The task branch is a release candidate, not a published release; version/tag changes require separate release approval.

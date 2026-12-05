# radioQ
A minimal internet radio for Omarchy, inspired by approved design 3.
Linux first, portable by design: C++17, Qt Quick/QML, Qt Network and Qt Multimedia. Keep platform integration (Omarchy theme, MPRIS, future native macOS media controls and packaging) separate from the radio core. Target both ARM64 and x86-64.
Build with bin/build, test with bin/test. No GitHub publication without explicit authorization.

## CLI

Use `radioq open` for the GUI; the following commands work without a display:

- `radioq search FM4 --country AT` — search Radio Browser, JSON output.
- `radioq favorites` and `radioq recent` — saved stations, JSON output.
- `radioq play <stream-url>` — foreground audio, stop with Ctrl+C.
- `radioq --help` and `radioq --version`.

The CLI player is independent of the GUI player.

## Appearance and keyboard

Settings offers Light, Dark, Follow system and Omarchy / system theme.
Theme choice and editable shortcuts persist across restarts.
Defaults: Ctrl+F search, Space play/stop, Up/Down navigate, Return play selected,
Ctrl+D add station, Ctrl+B favorite (selected station in Discover, playing station otherwise), Ctrl+, settings, F1 help, Ctrl+Q quit.

Click a station to select it; click its leading play triangle or press Return to play.
The accent-colored triangle identifies the playing station. Open station metadata via ⓘ or Ctrl+I; the separate window follows selection and hover.

Ctrl+I toggles the station information sidebar, which follows selection and hover without changing playback.

## Discover filters

Choose a country to enable its region selector (directory-supplied regions). Expand Browse genres to browse music families and select an individual genre. Country, region, genre and station name combine; clear filters to reset region and genre.

# radioQ

<img src="share/radioq.svg" width="72" alt="radioQ logo">

A minimal, keyboard-friendly internet radio player for Linux, built with Qt 6 and designed for Omarchy.

[![Test](https://github.com/klausleopold/radioQ/actions/workflows/test.yml/badge.svg)](https://github.com/klausleopold/radioQ/actions/workflows/test.yml) [![MIT license](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

![Discover radio stations](docs/radioq-discover.png)

## Features

- Discover stations by name, country, region and genre using Radio Browser.
- Save and reorder favorites; revisit recently played stations.
- See station metadata, choose custom artwork and adjust volume.
- Follow the system or Omarchy theme, or choose light or dark mode.
- Navigate with configurable keyboard shortcuts.
- Use the command-line player independently of the desktop application.

## Installation

On Arch Linux or Omarchy, install the build dependencies:

```sh
sudo pacman -S --needed base-devel cmake qt6-base qt6-declarative qt6-multimedia qt6-multimedia-ffmpeg qt6-svg noto-fonts
git clone https://github.com/klausleopold/radioQ.git
cd radioQ
bin/test
cmake --install build --prefix "$HOME/.local"
```

Run `radioq open` or select radioQ in your application launcher. Ensure `~/.local/bin` is in your PATH.

Linux is the supported platform. The C++17/Qt Quick code is designed to be portable; other distributions need equivalent Qt 6 development and multimedia packages. Other operating systems are not currently tested.

## Keyboard controls

| Shortcut | Action |
| --- | --- |
| Ctrl+F | Search stations |
| Up / Down | Select station |
| Enter | Play selected station |
| Space | Play / stop |
| Ctrl+B | Toggle favorite |
| Ctrl+D | Add station |
| Ctrl+I | Toggle station information |
| Ctrl+, | Settings |
| F1 | Help |
| Ctrl+Q | Quit |

Click a station to select it without interrupting playback. The accent-colored play symbol marks the playing station.

## Command line

- `radioq search FM4 --country AT` — search, JSON output
- `radioq favorites` / `radioq recent` — JSON output
- `radioq play <stream-url>` — foreground audio, stop with Ctrl+C
- `radioq --help` / `radioq --version`

## Data and privacy

Favorites, recent stations, artwork overrides and settings are stored locally using Qt settings. Discover queries go to Radio Browser. Playback and station artwork requests contact the respective third-party servers; the artwork browser also queries Wikimedia Commons and station websites. These services may receive your IP address and request details. There is no radioQ account or hosted backend.

## Development

Run `bin/build` to build and `bin/test` to run the offscreen Qt test suite. See [Contributing](CONTRIBUTING.md) and [Changelog](CHANGELOG.md).

## Credits

Station directory: [Radio Browser](https://www.radio-browser.info/). Artwork search: [Wikimedia Commons](https://commons.wikimedia.org/). Starter files adapted from Omarchy app templates by David Heinemeier Hansson.

MIT licensed; see [LICENSE](LICENSE).

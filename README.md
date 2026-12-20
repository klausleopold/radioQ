# radioQ

<img src="share/radioq.svg" width="72" alt="radioQ logo">

A minimal, keyboard-friendly internet radio player for Linux, built with Qt 6.

[![Test](https://github.com/klausleopold/radioQ/actions/workflows/test.yml/badge.svg)](https://github.com/klausleopold/radioQ/actions/workflows/test.yml) [![MIT license](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

![Discover radio stations](docs/radioq-discover.png)

## Features

- Browse Discover by clicks in the last 24 hours, rising popularity, community votes, or random selection. Radio Browser clicks are not listener counts.
- Filter by country, region and genre, or type a station name to search within those filters. Clear the query (or press Esc in the search field) to return to the last browsing view.
- Save and reorder favorites; revisit recently played stations.
- See station metadata with clickable website and stream links, choose custom artwork and adjust volume. Logo search checks the station website first, then offers alternatives from Radio Browser and Wikimedia Commons.
- See the currently playing song next to the station in the footer; track metadata updates automatically when the broadcaster provides it.
- Follow the native system theme (Omarchy colors, or the desktop palette provided by Qt), or choose a fixed light or dark mode.
- Choose English, German, or the system UI language; search editable shortcuts by action or key combination.
- Navigate with configurable keyboard shortcuts.
- Control playback from the desktop media widget or hardware media keys via MPRIS 2 (Omarchy, KDE Plasma, GNOME and other MPRIS clients).
- Control the same player from the CLI or use independent foreground playback.

## Installation

On Arch Linux or Omarchy, install the build dependencies:

```sh
sudo pacman -S --needed base-devel cmake dbus qt6-base qt6-declarative qt6-multimedia qt6-multimedia-ffmpeg qt6-svg noto-fonts
git clone https://github.com/klausleopold/radioQ.git
cd radioQ
git checkout v1.2.1
bin/test
cmake --install build --prefix "$HOME/.local"
```

Run `radioq open` or select radioQ in your application launcher. Ensure `~/.local/bin` is in your PATH.

Linux is the supported platform. The C++17/Qt Quick code is designed to be portable; other distributions need equivalent Qt 6 development and multimedia packages. Other operating systems are not currently tested. Omarchy has been tested directly; KDE Plasma and GNOME integration is based on Qt and MPRIS standards and has not yet been verified on those desktops.

## Keyboard controls

| Shortcut | Action |
| --- | --- |
| Ctrl+F | Search stations |
| Up / Down | Select station |
| Enter | Play selected station |
| Space | Play / stop |
| Ctrl+B | Toggle favorite |
| Ctrl+N | Add station |
| Ctrl+I | Toggle station information |
| Ctrl+, | Settings |
| F6 / Shift+F6 | Change work area |
| Ctrl+Z / Ctrl+Shift+Z | Undo / redo saved-station edits |
| Shift+F10 | Station actions |
| F1 | Help |
| Ctrl+Q | Quit |

In Settings, click a shortcut and press the new combination. Conflicting assignments are rejected with a warning; Escape cancels recording. Delete disables the focused shortcut, and Reset all shortcuts restores the defaults. Existing assignments are preserved.

Click a station to select it without interrupting playback, or double-click it to play it immediately. The information sidebar follows deliberate station selection, not mouse hover. The accent-colored play symbol marks the playing station.

In the cover picker, Tab moves from the keyword field to the logo grid, Shift+Tab moves back, arrow keys navigate the grid, and Enter applies the selected image. Escape closes the picker.

## Now playing

The footer shows the active station and playback status on the left, with the
current artist and title alongside them when available. Selecting a different
station without playing it does not change the title. The title is cleared
when playback stops or the station changes. Long titles wrap or elide at
narrow window sizes.

radioQ requests ICY metadata directly from the playing stream and refreshes
it approximately every 30 seconds (every two minutes if unavailable). If
ICY has no title, recognized servers can provide one through their documented
public interfaces: [Icecast 2.4 JSON statistics](https://icecast.org/docs/icecast-2.4.1/server-stats.html),
[AzuraCast Now Playing](https://www.azuracast.com/docs/developers/now-playing-data/)
and [SHOUTcast DNAS public statistics](https://sc-mirror.shoutca.st/docs/DNAS_Server_JSON_Responses.html).
These fallbacks require an identifiable station/mount on the stream server.
Qt's own media metadata remains a fallback when no supported live source is
recognized. Requests are bounded, independent of audio playback, and only
made while playing. No website scraping, music recognition, or private APIs
are used. If no title is supplied, the track area is empty.

The [official FM4 MP3 streams](https://fm4.orf.at/story/frequenzen-streams100/fm4-frequenzen-und-streams)
supply ICY metadata, which can include programme names as well as songs.
Other stations may provide no track details, delayed updates, or programme
information instead of separate artist/title fields.

## Desktop media controls

radioQ publishes a standard MPRIS 2 player on the Linux session D-Bus. No desktop-specific extension is required; the desktop or media-key manager must support MPRIS. The player reports its station, track title (when supplied by the stream), artwork, playback state and volume.

Play/Pause resumes live playback rather than replaying buffered radio. Next and Previous use the station list from which playback started, even if you browse somewhere else. Seeking is unavailable for live radio. If several media players are running, select radioQ in your desktop's media widget.

With the optional `playerctl` utility:

```sh
playerctl --player=radioq play-pause
playerctl --player=radioq next
playerctl --player=radioq metadata
```

## Command line

Use `radioq status --json`, `radioq list`, `radioq add NAME URL`, `radioq play ID`,
or `radioq volume 0.4`. The CLI controls the open GUI and shares its saved
stations. Independent foreground playback is available with `radioq play --foreground URL`.

See [CLI reference](docs/CLI.md) for commands, exit codes, import/export and isolated profiles.

## Data and privacy

Favorites, recent stations, artwork overrides and settings are stored locally using Qt settings. Discover queries go to Radio Browser. Playback, bounded now-playing metadata requests and station artwork requests contact the respective third-party servers; the artwork browser also queries Wikimedia Commons and station websites. These services may receive your IP address and request details. There is no radioQ account or hosted backend.

## Development

Run `bin/build` to build and `bin/test` to run the offscreen Qt test suite. See [Contributing](CONTRIBUTING.md) and [Changelog](CHANGELOG.md).

## Credits

Station directory: [Radio Browser](https://www.radio-browser.info/). Artwork search: [Wikimedia Commons](https://commons.wikimedia.org/). Starter files adapted from Omarchy app templates by David Heinemeier Hansson.

MIT licensed; see [LICENSE](LICENSE).

## Text selection

Keyboard and mouse text selection use a dedicated opaque pair (background / text): light #D9C6EB / #292334 (9.56:1), dark #584361 / #EFE6DC (7.12:1). List selection and focus accents are separate.

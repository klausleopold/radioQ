# radioQ command line

The executable is shared with the desktop application. When the GUI is open,
the CLI sends commands to that profile's local owner. There is no TCP listener
or background daemon. A second GUI on the same profile is refused. When no GUI
is running, saved-station and volume commands acquire the same owner lock,
apply the same backend logic, then exit. Playback control requires an open
player; `play URL` without an owner retains foreground playback compatibility.

## Commands

```sh
radioq status --json
radioq list --json
radioq add "Station" https://example.org/radio --json
radioq favorite ID off --json
radioq play ID --json
radioq pause
radioq resume
radioq next
radioq previous
radioq stop
radioq volume 0.4
radioq export > favorites.json
radioq import favorites.json --json
radioq play --foreground https://example.org/radio
```

Use the exact `id` from `list`, `recent` or `search`. Directory UUIDs
and newly added local UUIDs are stable; older entries without a UUID retain
their existing URL identity until edited. Editing a saved station preserves
its ID and artwork where possible. A playing stream is a separate playback
snapshot; changing the saved station does not interrupt it.

Export is a JSON array; import merges new stations and preserves existing
entries when IDs or stream URLs match. It validates every entry before
changing the list and does not silently replace a station. The import limit is
48 KB per file. This is a favorites exchange, not a backup of all settings.

Results with `--json`: `{"version":1,"ok":true,"exitCode":0,"data":...}`.
Errors go to stderr with `ok:false`, `exitCode` and `error.message`.
Without the option, list and search commands retain JSON array output;
other commands return the result data. Help/version remain plain text.
Playback acceptance does not prove that the network stream is audible: use
`status` to observe the player. The status result includes the current
`title` (artist and track as supplied by the broadcaster, or an empty string
when unavailable or stopped).

| Exit | Meaning |
|---|---|
| 0 | Command completed or playback request accepted |
| 1 | Independent foreground playback failed |
| 2 | Invalid command or data |
| 3 | Station not found |
| 4 | Player unavailable or profile busy |
| 5 | Directory search failed |
| 6 | Command outcome unknown; query status before retrying |

## Isolated profiles

```sh
profile="$(mktemp -d)"
radioq --profile "$profile" add "Test" https://example.invalid/test
radioq --profile "$profile" open
radioq --profile "$profile" list --json
```

An absolute profile root isolates settings, data and cache. The isolated GUI
does not publish MPRIS on the desktop session bus and does not monitor Omarchy
theme/language files. For automated tests use synthetic data, private D-Bus,
offscreen Qt and an isolated runtime directory; never copy productive profiles
into test fixtures. The CLI does not automatically start a GUI or daemon.

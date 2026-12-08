#!/usr/bin/env bash
set -euo pipefail
b="$1"
p="$(mktemp -d)"
pid=
cleanup() {
  if [[ -n "$pid" ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
  rm -rf -- "$p"
}
trap cleanup EXIT
mkdir -p "$p"/{home,runtime}
chmod 700 "$p/runtime"
export HOME="$p/home" XDG_RUNTIME_DIR="$p/runtime" QT_QPA_PLATFORM=offscreen
unset HYPRLAND_INSTANCE_SIGNATURE OMARCHY_PATH
cli() { "$b" --profile "$p/profile" "$@"; }
cli add "Synthetic first" https://example.invalid/first --json
cli export > "$p/favorites.json"
grep -q 'Synthetic first' "$p/favorites.json"
if cli add "Duplicate" https://example.invalid/first --json; then exit 1; fi
"$b" --profile "$p/profile" open > "$p/gui.log" 2>&1 &
pid=$!
for i in {1..30}; do
  if cli status --json > "$p/status.json" 2>/dev/null; then
    # Verify the GUI actually owns its profile; an offline status alone is insufficient.
    if ! timeout 2 "$b" --profile "$p/profile" open > "$p/duplicate.log" 2>&1 && grep -q "profile already in use" "$p/duplicate.log"; then break; fi
  fi
  sleep .1
done
kill -0 "$pid"
grep -q 'profile already in use' "$p/duplicate.log"
cli add "Synthetic second" https://example.invalid/second --json
cli volume .23 --json
cli status --json | grep -q '0.23'
cli list --json | grep -q 'Synthetic second'
cli favorite https://example.invalid/first off --json
if cli list --json | grep -q 'Synthetic first'; then exit 1; fi
cli import "$p/favorites.json" --json
cli list --json | grep -q 'Synthetic first'
kill "$pid"; wait "$pid" || true; pid=
cli list --json | grep -q 'Synthetic second'
cli status --json | grep -q '0.23'
"$b" --profile "$p/other" list --json > "$p/other.json"
if grep -q 'Synthetic' "$p/other.json"; then exit 1; fi

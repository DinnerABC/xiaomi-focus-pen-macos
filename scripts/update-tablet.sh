#!/bin/bash
# Run over SSH as the logged-in tablet user, with the candidate as argument.
set -euo pipefail
app='/Applications/Xiaomi Pen.app'
exe='Contents/MacOS/xiaomi-pen-status'
candidate=${1:?Expected a staged Xiaomi Pen.app}
action=${2:---check}
case "$action" in --check|--update|--migrate) ;; *) exit 64 ;; esac
[[ -d "$app" && ! -L "$app" && -d "$candidate" && ! -L "$candidate" ]]
for bundle in "$app" "$candidate"; do
    codesign --verify --strict --deep "$bundle"
    [[ $(plutil -extract CFBundleIdentifier raw "$bundle/Contents/Info.plist") == org.unixnu.xiaomi-pen-status ]]
done
dr() { codesign -d -r- "$1" 2>&1 | sed -n 's/^#\{0,1\} *designated => //p'; }
previous=$(dr "$app")
next=$(dr "$candidate")
[[ "$next" == 'identifier "org.unixnu.xiaomi-pen-status" and certificate leaf = H"'* ]] ||
    { echo 'Refusing unpinned signer.' >&2; exit 1; }
if cmp -s "$app/$exe" "$candidate/$exe"; then
    echo 'Unchanged, leaving the application running.'
    exit 0
fi
if [[ "$previous" != "$next" ]]; then
    echo "Installed: $previous"
    echo "Candidate: $next"
    [[ "$action" == --migrate && "$previous" == 'cdhash H"'* ]] ||
        { echo 'Identity changed. Existing application preserved.' >&2; exit 2; }
else
    codesign --verify --strict "-R=$previous" "$candidate"
    codesign --verify --strict "-R=$next" "$app"
fi
"$candidate/$exe" --probe-api
[[ "$action" != --check ]] || exit 0
[[ $(stat -f %Su /dev/console) == "$(id -un)" && -w /Applications ]]
stage=$(mktemp -d /Applications/.pen-update.XXXXXX)
trap 'rm -rf "$stage/new.app"; rmdir "$stage" 2>/dev/null || true' EXIT
ditto "$candidate" "$stage/new.app"
codesign --verify --strict --deep "-R=$next" "$stage/new.app"
# Only stop this specific application, never the old system daemon.
pattern='^(/System/Volumes/Data)?/Applications/Xiaomi Pen[.]app/Contents/MacOS/xiaomi-pen-status( |$)'
pkill -TERM -U "$(id -u)" -f "$pattern" || true
for n in {1..40}; do
    pgrep -U "$(id -u)" -f "$pattern" >/dev/null || break
    sleep 0.1
done
if pgrep -U "$(id -u)" -f "$pattern" >/dev/null; then exit 1; fi
mv "$app" "$stage/previous.app"
if mv "$stage/new.app" "$app" && open "$app" && sleep 3 && pgrep -U "$(id -u)" -f "$pattern" >/dev/null; then
    echo "Updated. Verified running process."
    # A root-owned previous bundle may require admin cleanup.
    rm -rf "$stage/previous.app" 2>/dev/null || echo "Cleanup required: $stage/previous.app"
else
    if [[ -d "$app" ]]; then mv "$app" "$stage/new.app"; fi
    mv "$stage/previous.app" "$app"
    open "$app"
    exit 1
fi

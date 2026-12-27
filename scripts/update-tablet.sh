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
[[ $(stat -f %Su /dev/console) == "$(id -un)" && $(id -u) != 0 ]]
# An administrator-writable /Applications may still protect a root-owned
# bundle from renames. Prepare the staging directory before stopping the UI.
admin=(/usr/bin/env)
if [[ $(stat -f %u "$app") == 0 || ! -w /Applications ]]; then
    sudo -n /usr/bin/true 2>/dev/null || sudo -v
    admin=(sudo -n)
fi
stage=$("${admin[@]}" mktemp -d /Applications/.pen-update.XXXXXX)
cleanup() {
    "${admin[@]}" rm -rf "$stage/new.app"
    "${admin[@]}" rmdir "$stage" 2>/dev/null || true
}
trap cleanup EXIT
"${admin[@]}" ditto "$candidate" "$stage/new.app"
if [[ ${admin[0]} == sudo ]]; then
    sudo -n chown -R root:admin "$stage/new.app"
    sudo -n chmod -R a+rX "$stage/new.app"
fi
"${admin[@]}" codesign --verify --strict --deep "-R=$next" "$stage/new.app"
pattern='^(/System/Volumes/Data)?/Applications/Xiaomi Pen[.]app/Contents/MacOS/xiaomi-pen-status( |$)'
running() { pgrep -U "$(id -u)" -f "$pattern" >/dev/null; }
if running; then
    pkill -TERM -U "$(id -u)" -f "$pattern" || true
    for n in {1..40}; do
        running || break
        sleep 0.1
    done
    if running; then exit 1; fi
fi
if ! "${admin[@]}" mv "$app" "$stage/previous.app"; then
    open "$app"
    exit 1
fi
if "${admin[@]}" mv "$stage/new.app" "$app" &&
   codesign --verify --strict --deep "-R=$next" "$app" &&
   open "$app" && sleep 3 && running; then
    echo "Updated. Verified running process."
    "${admin[@]}" rm -rf "$stage/previous.app"
else
    if [[ -d "$app" ]]; then "${admin[@]}" mv "$app" "$stage/new.app"; fi
    "${admin[@]}" mv "$stage/previous.app" "$app"
    open "$app"
    exit 1
fi

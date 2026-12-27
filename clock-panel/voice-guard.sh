#!/bin/sh
# Called before the stock manager selects /var/upgrade/sair at boot.
set -eu
state=/var/upgrade/.desk-info-panel-v1
voice=/var/upgrade/sair
[ -f "$state/voice.md5" ] && [ -f "$voice" ] && [ ! -L "$voice" ] || exit 0
expected=dd030d83a19c3c81cbbced502d0f1a2b
[ "$(cat "$state/voice.md5")" = "$expected" ] || exit 0
[ "$(md5sum "$voice" | cut -d ' ' -f1)" = "$expected" ] || exit 0
n=$(cat "$state/short-boots" 2>/dev/null || true)
case "$n" in
    1|2) n=$((n+1)) ;;
    3) mv "$voice" "$state/voice-disabled"; sync; exit 0 ;;
    *) n=1 ;;
esac
echo "$n" > "$state/short-boots"
sync
(
    sleep 120
    if [ -s /tmp/sair_state.json ] && [ -n "$(pidof sair)" ]; then
        rm -f "$state/short-boots"
    fi
) </dev/null >/dev/null 2>&1 &
exit 0

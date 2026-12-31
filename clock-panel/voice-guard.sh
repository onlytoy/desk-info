#!/bin/sh
# Called before the stock manager selects /var/upgrade/sair at boot.
set -eu
state=/var/upgrade/.desk-info-panel-v1
voice=/var/upgrade/sair
[ -f "$state/voice.md5" ] && [ -f "$voice" ] && [ ! -L "$voice" ] || exit 0
expected=$(cat "$state/voice.md5")
case "$expected" in
    dd030d83a19c3c81cbbced502d0f1a2b|1c72e43e635338c1010cac8050341df3) ;;
    *) exit 0 ;;
esac
[ "$(md5sum "$voice" | cut -d ' ' -f1)" = "$expected" ] || exit 0
n=$(cat "$state/short-boots" 2>/dev/null || true)
case "$n" in
    1|2) n=$((n+1)) ;;
    3) mv "$voice" "$state/voice-disabled"; sync; exit 0 ;;
    *) n=1 ;;
esac
(
    # Only count actual starts. A charging-only session has no launcher.
    while [ -z "$(pidof launcher)" ]; do
        [ -f "$state/voice.md5" ] && [ -x "$voice" ] || exit 0
        sleep 5
    done
    [ -f "$state/voice.md5" ] || exit 0
    echo "$n" > "$state/short-boots"
    sync
    sleep 120
    if [ -s /tmp/sair_state.json ] && [ -n "$(pidof sair)" ]; then
        rm -f "$state/short-boots"
    fi
) </dev/null >/dev/null 2>&1 &
exit 0

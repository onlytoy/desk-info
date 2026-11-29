#!/bin/sh
package=/var/upgrade/desk-clock-standalone
previous=/var/upgrade/start_desk.pre-standalone.sh
runtime=/tmp/desk-clock-canary-20261123
exec >>/tmp/desk-clock-start.log 2>&1

fallback() {
    echo "$(date +%T) Using previous desktop startup: $1"
    if [ -x "$previous" ] && [ -z "$(pidof desk-info)" ]; then
        exec "$previous"
    fi
    exit 1
}

[ -e "$runtime" ] && exit 0
for file in guard run-launcher launcher launcher.res launcher_zh_CN.str libclockcard.so desk-info-weather control; do
    [ -r "$package/$file" ] || fallback "Missing $file"
done

ready=0
for n in $(seq 1 120); do
    voice=$(pidof sair)
    if [ -n "$voice" ] && [ -n "$(pidof launcher)" ] &&
        [ "$(cat /tmp/sair_state.json 2>/dev/null)" = '{"state":"Idle"}' ]; then
        ready=1
        break
    fi
    sleep 1
done
[ "$ready" = 1 ] || fallback 'Desktop and idle voice did not become ready'
mkdir "$runtime" || exit 1
for file in guard run-launcher launcher launcher.res launcher_zh_CN.str libclockcard.so desk-info-weather control; do
    cp -p "$package/$file" "$runtime/$file" || fallback "Could not copy $file"
done
start-stop-daemon -S -b -x "$runtime/guard" || fallback 'Could not start the desktop guard'

for n in $(seq 1 90); do
    if [ -e "$runtime/recovery-needed" ]; then
        echo 'Desktop guard reported that recovery needs attention'
        exit 1
    fi
    [ ! -e "$runtime/finished" ] || fallback 'Desktop guard restored the original launcher'
    if [ -e "$runtime/live" ]; then break; fi
    sleep 1
done
if [ ! -e "$runtime/live" ]; then
    touch "$runtime/finish"
    echo 'Desktop guard did not become ready'
    exit 1
fi

running=$(pidof launcher)
for n in $(seq 1 12); do
    [ ! -e "$runtime/recovery-needed" ] || exit 1
    [ ! -e "$runtime/finished" ] || fallback 'Desktop guard restored the original launcher'
    if [ "$(pidof launcher)" != "$running" ] || [ "$(pidof sair)" != "$voice" ]; then
        touch "$runtime/finish"
        echo 'Desktop or voice process changed during verification'
        exit 1
    fi
    sleep 1
done
touch "$runtime/keep" || exit 1
for n in $(seq 1 8); do
    [ ! -e "$runtime/finished" ] || fallback 'Desktop guard restored the original launcher'
    if [ -e "$runtime/accepted" ]; then
        echo "$(date +%T) Standalone desktop started, launcher=$running voice=$voice"
        exit 0
    fi
    sleep 1
done
echo 'Desktop guard did not confirm startup'
exit 1

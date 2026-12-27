#!/bin/sh
package=/var/upgrade/desk-clock-standalone
previous=/var/upgrade/start_desk.pre-standalone.sh
runtime=/tmp/desk-clock-canary-20261123
exec >>/tmp/desk-clock-start.log 2>&1

mobile=/var/upgrade/desk-mobile
overlay=0
digest(){ md5sum "$1" 2>/dev/null | cut -d ' ' -f 1; }
fallback() {
    if [ "$overlay" = 1 ] && [ -f "$runtime/restored" ] && [ -x "$mobile/pre-mobile.sh" ]; then
        echo "Mobile desktop exited, starting known radio build"
        mv "$runtime" /tmp/desk-rejected-mobile-$$ && exec "$mobile/pre-mobile.sh"
        exit 1
    fi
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
if [ ! -e "$mobile/disabled" ] && [ "$(digest "$mobile/mobile.gz")" = eba7798ab79cb3f08fa7f41d5c8d7f44 ] &&
   [ -x "$mobile/desk-web" ] && [ "$(digest "$mobile/desk-web")" = d0499d3bf41075fc31514746f017ca0c ] &&
   [ "$(digest "$mobile/index.html")" = 92b1f6e16951c9862cb6deb5eaee0ae2 ]; then
    if gzip -dc "$mobile/mobile.gz" > "$runtime/new.so" &&
       [ "$(digest "$runtime/new.so")" = 98a19dce820efbb9394baa0bc2fc566a ] &&
       gzip -dc "$mobile/weather.gz" > "$runtime/new-weather" &&
       [ "$(digest "$runtime/new-weather")" = 32bdb3346eaaece8e2d8c4b2e1f2ba96 ] &&
       chmod 755 "$runtime/new.so" "$runtime/new-weather" &&
       mv "$runtime/new-weather" "$runtime/desk-info-weather" &&
       mv "$runtime/new.so" "$runtime/libclockcard.so"; then
        overlay=1
    fi
fi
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
        if [ "$overlay" = 1 ] && [ -z "$(pidof desk-web)" ]; then
            start-stop-daemon -S -b -x "$mobile/desk-web"
            echo "Starting local phone controls"
        fi
        exit 0
    fi
    sleep 1
done
echo 'Desktop guard did not confirm startup'
exit 1

#!/bin/sh
[ ! -e /var/upgrade/.desk-info-panel-v1/voice-disabled ] || exit 0
package=/var/upgrade/desk-clock-standalone
prefs=/var/upgrade/desk-mobile
runtime=/tmp/desk-clock-canary-20261123
exec >>/tmp/desk-clock-start.log 2>&1

fallback() {
    echo "$(date +%T) Using previous desktop startup: $1"
    exit 1
}

[ -e "$runtime" ] && exit 0
(cd "$package" && md5sum -c MD5SUMS) || fallback 'Clock files damaged'
# Charger power can run test.sh hours before the power button starts the apps.
echo "$(date +%T) Waiting for launcher and idle voice"
stable=0
last=
while :; do
    [ ! -e "$runtime" ] && [ -d "$package" ] || exit 0
    [ ! -e /var/upgrade/.desk-info-panel-v1/voice-disabled ] || exit 0
    if [ ! -e "$package/.factory-voice" ] && [ ! -s /tmp/sair_state.json ]; then
        last=
        sleep 5
        continue
    fi
    voice=$(pidof sair)
    launcher=$(pidof launcher)
    if [ -n "$voice" ] && [ -n "$launcher" ]; then
        if [ -e "$package/.factory-voice" ]; then
            if [ ! -e /var/upgrade/sair ] && [ ! -e /tmp/sair_state.json ] &&
               [ "$(readlink /proc/$voice/exe)" = /usr/bin/sair ] &&
               [ -n "$(pidof manager)" ] && [ "$last" = "$voice/$launcher" ]; then
                stable=$((stable+1))
                if [ "$stable" -ge 8 ]; then break; fi
            else
                stable=0
            fi
        elif [ "$(cat /tmp/sair_state.json 2>/dev/null)" = '{"state":"Idle"}' ]; then
            [ "$last" != "$voice/$launcher" ] || break
            last="$voice/$launcher"
            sleep 2
            continue
        fi
    else
        stable=0
    fi
    if [ -n "$voice" ] && [ -n "$launcher" ] && [ -e "$package/.factory-voice" ]; then
        last="$voice/$launcher"
        sleep 1
    else
        last=
        sleep 5
    fi
done
echo "$(date +%T) Ready launcher=$launcher voice=$voice"
mkdir "$runtime" || exit 1
mkdir -p "$prefs" || fallback 'Could not open preferences'
for file in guard run-launcher launcher launcher.res launcher_zh_CN.str control desk-web; do
    cp -p "$package/$file" "$runtime/$file" || fallback "Could not copy $file"
done
gzip -dc "$package/mobile.gz" > "$runtime/libclockcard.so" &&
gzip -dc "$package/weather.gz" > "$runtime/desk-info-weather" &&
(cd "$runtime" && md5sum -c "$package/RUNTIME") &&
chmod 755 "$runtime/libclockcard.so" "$runtime/desk-info-weather" || fallback 'Runtime verification failed'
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
        if [ -z "$(pidof desk-web)" ]; then
            start-stop-daemon -S -b -x "$runtime/desk-web" || echo 'Phone controls failed to start'
        fi
        exit 0
    fi
    sleep 1
done
echo 'Desktop guard did not confirm startup'
exit 1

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
# The stock USB transfer screen holds launcher open even when voice is idle.
usb=/sys/class/android_usb/android0
waiting_usb=0
stable=0
last=
while :; do
    [ ! -e "$runtime" ] && [ -d "$package" ] || exit 0
    [ ! -e /var/upgrade/.desk-info-panel-v1/voice-disabled ] || exit 0
    if [ "$(cat "$usb/state" 2>/dev/null)" = CONFIGURED ] &&
       grep -q mass_storage "$usb/functions" 2>/dev/null; then
        if [ "$waiting_usb" = 0 ]; then
            echo "$(date +%T) Waiting for USB transfer mode to end"
            waiting_usb=1
        fi
        last=
        stable=0
        sleep 3
        continue
    fi
    if [ "$waiting_usb" = 1 ]; then
        echo "$(date +%T) USB disconnected, waiting for stock launcher"
        waiting_usb=0
        sleep 5
        continue
    fi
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
asset() {
    case "$1" in
        launcher|launcher.res) dir=/var/upgrade/.desk-info-panel-v1/original ;;
        mobile.gz|weather.gz|pods.tgz) dir=$prefs ;;
        *) dir=$package ;;
    esac
    if [ "$dir" != "$package" ] && grep -Fq "  $dir/$1" "$package/MD5SUMS"; then
        echo "$dir/$1"
    else
        echo "$package/$1"
    fi
}
for file in guard run-launcher launcher launcher.res launcher_zh_CN.str control desk-web desk-musicd; do
    cp -p "$(asset "$file")" "$runtime/$file" || fallback "Could not copy $file"
done
chmod 755 "$runtime/launcher" || fallback 'Could not enable launcher'
pods=/tmp/desk-pods
[ ! -L "$pods" ] && mkdir -p "$pods" &&
(cd "$pods" && tar xzf - < "$(asset pods.tgz)" && md5sum -c "$package/PODS") &&
chmod 755 "$pods/podsync" || fallback 'Podcast extraction or verification failed'
gzip -dc "$(asset mobile.gz)" > "$runtime/libclockcard.so" &&
gzip -dc "$(asset weather.gz)" > "$runtime/desk-info-weather" &&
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
        if [ -z "$(pidof podsync)" ]; then
            start-stop-daemon -S -b -x "$pods/podsync" || echo 'Podcast service failed to start'
        fi
        if [ -z "$(pidof desk-musicd)" ]; then
            start-stop-daemon -S -b -x "$runtime/desk-musicd" || echo 'Music service failed to start'
        fi
        if [ -z "$(pidof desk-web)" ]; then
            start-stop-daemon -S -b -x "$runtime/desk-web" || echo 'Phone controls failed to start'
        fi
        exit 0
    fi
    sleep 1
done
echo 'Desktop guard did not confirm startup'
exit 1

#!/bin/sh
# Optional add-on for the managed v1.1.0 stable USB desktop only.
set -eu
cd "$(dirname "$0")"
root=/var/upgrade
pkg=$root/desk-clock-standalone
state=$root/.desk-info-panel-v1
app=$root/desk-mobile
boot=$pkg/start-desk.sh
runtime=/tmp/desk-clock-canary-20261123
base=eb2a6b5e4ecf2282d6dd67a06e0932c2
fail(){ echo "$*" >&2; exit 1; }
hash(){ md5sum "$1" | cut -d ' ' -f1; }
check(){ [ -f "$1" ] && [ "$(hash "$1")" = "$2" ] || fail "Unexpected file: $1"; }
[ "$#" = 1 ] || fail "Usage: sh addon.sh install|restore"
lock=/tmp/.desk-info-panel-lock
mkdir "$lock" || fail 'Another operation is in progress.'
trap 'rmdir "$lock"' EXIT
[ ! -e "$state/pending" ] && [ ! -e "$root/start_desk.sh" ] &&
[ "$(cat "$state/managed")" = hook ] && [ "$(cat "$pkg/.desk-info-panel")" = stable ] &&
grep -Fxq '[ -x /var/upgrade/desk-clock-standalone/start-desk.sh ] && /var/upgrade/desk-clock-standalone/start-desk.sh & # desk-info-panel' "$root/test.sh" ||
    fail 'Requires the managed v1.1.0 stable USB clock with the standard hook.'
next=$pkg/.faces-boot-new
[ ! -e "$next" ] || fail 'Incomplete operation. Check the boot files before continuing.'
case "$1" in
restore)
    check "$app/pre-mobile.sh" "$base"
    check "$boot" "$(hash start_desk.sh)"
    [ ! -e "$root/desk-mobile.saved" ] || fail 'Backup directory already exists.'
    cp "$app/pre-mobile.sh" "$next"
    check "$next" "$base"
    chmod 755 "$next"
    sync
    mv "$next" "$boot"
    sync
    mv "$app" "$root/desk-mobile.saved"
    ;;
install)
    check "$boot" "$base"
    [ ! -e "$app" ] && [ ! -e "$root/desk-mobile.new" ] || fail 'Existing extension or staging directory. Nothing changed.'
    [ -e "$runtime/accepted" ] && [ ! -e "$runtime/finished" ] && [ ! -e "$runtime/recovery-needed" ] &&
    [ -n "$(pidof sair)" ] && [ -z "$(pidof desk-web)" ] &&
    grep -q '/libclockcard.so' "/proc/$(pidof launcher)/maps" || fail 'Start and verify the stable desktop first.'
    check "$pkg/guard" dd6ba1c10082257af5e2bac101efd546
    check "$pkg/launcher" e68708ccad6b55ed3174b03dc37830db
    check "$pkg/launcher.res" 41a688c2729cee6b3050bd49d6f4af84
    check "$pkg/launcher_zh_CN.str" d4cee2d4e1bcc9b2d6a76e691278f074
    check "$pkg/run-launcher" e6b2489b2b05c6d7ac1600d0bde663a6
    check "$pkg/libclockcard.so" 194789a792517509b692ee321929a67b
    check "$pkg/desk-info-weather" f2af81035ce03179c36c35009ee96f0c
    check "$pkg/control" 8b3cc86dee315e54c8c4587386ee136b
    for f in guard launcher launcher.res launcher_zh_CN.str run-launcher libclockcard.so desk-info-weather control; do
        cmp -s "$pkg/$f" "$runtime/$f" || fail "Running clock mismatch: $f"
    done
    md5sum -c MD5SUMS
    sh -n start_desk.sh
    gzip -dc mobile.gz >/dev/null && gzip -dc weather.gz >/dev/null || fail 'Bad archive'
    available=$(df -k "$root" | awk 'END {print $(NF-2)}')
    [ "$available" -ge 1280 ] || fail 'Need 1280 KiB free on /var/upgrade.'
    new=$root/desk-mobile.new
    mkdir "$new"
    cp "$boot" "$new/pre-mobile.sh"
    check "$new/pre-mobile.sh" "$base"
    for f in mobile.gz weather.gz desk-web index.html; do
        cp "$f" "$new/$f"
        cmp -s "$f" "$new/$f" || fail "Copy failed: $f"
    done
    chmod 755 "$new/desk-web" "$new/pre-mobile.sh"
    cp start_desk.sh "$next"
    cmp -s start_desk.sh "$next" || fail 'Boot copy failed'
    chmod 755 "$next"
    sync
    mv "$new" "$app"
    sync
    mv "$next" "$boot"
    ;;
*) fail 'Unknown action' ;;
esac
sync
echo 'Done. Reboot normally when the assistant is idle.'

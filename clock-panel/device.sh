#!/bin/sh
# Run with BusyBox sh. The caller supplies a fresh, verified USB staging directory.
set -eu
action=$1
stage=$2
root=/var/upgrade
package=$root/desk-clock-standalone
state=$root/.desk-info-panel-v1
hook=$root/test.sh
runtime=/tmp/desk-clock-canary-20261123
log=/tmp/desk-clock-start.log
line='[ -x /var/upgrade/desk-clock-standalone/start-desk.sh ] && /var/upgrade/desk-clock-standalone/start-desk.sh & # desk-info-panel'
names='guard run-launcher launcher launcher.res launcher_zh_CN.str libclockcard.so desk-info-weather control'
fail() { echo "$*" >&2; exit 1; }
digest() { md5sum "$1" | cut -d ' ' -f1; }
accepted() {
    [ -f "$runtime/accepted" ] && [ ! -e "$runtime/finished" ] &&
    [ ! -e "$runtime/recovery-needed" ] && grep -q 'Standalone desktop started' "$log" &&
    [ -n "$(pidof sair)" ] && grep -q '/libclockcard.so' "/proc/$(pidof launcher)/maps"
}
if [ "$action" = status ]; then
    if [ -e "$state/pending" ]; then fail '上次操作中断。请点「恢复安装前版本」，再重新安装。'; fi
    if [ ! -d "$package" ]; then echo '设备上没有独立时钟包。'; exit 0; fi
    if [ ! -e "$state/managed" ]; then echo '检测到已有时钟目录，来自手动安装。'; fi
    if [ -f "$state/managed" ] && [ "$(cat "$state/managed")" = hook ] &&
       ! grep -Fxq "$line" "$hook"; then fail '开机入口已变更，请重新安装。'; fi
    case "$(cat "$package/.desk-info-panel" 2>/dev/null || true)" in
        stable) echo '已安装正式版。' ;;
        compat) echo '已安装兼容测试版。' ;;
    esac
    if accepted; then
        for f in $names; do
            cmp -s "$package/$f" "$runtime/$f" || fail '运行文件与安装包不同，请正常重启后再检查。'
        done
        echo '已验证：时钟启动日志、运行中的桌面和八个运行文件一致。'
    else
        echo '尚未确认时钟启动。请正常重启，等助手空闲约两分钟，再检查。'
        if [ -f "$log" ]; then tail -n 5 "$log"; fi
    fi
    exit 0
fi

lock=/tmp/.desk-info-panel-lock
mkdir "$lock" || fail '另一项操作正在进行。若电脑意外断开，请重启设备后恢复。'
cleanup() {
    if [ "$action" = install ] && [ ! -e "$state/pending" ]; then
        rm -rf "$state/new" "$state/hook.new"
    fi
    rmdir "$lock"
}
trap cleanup EXIT
case "$action" in
restore)
    [ -f "$state/baseline" ] || fail '设备上没有本安装器创建的备份。'
    touch "$state/pending"
    if [ -f "$hook" ] && grep -Fxq "$line" "$hook"; then
        cp -p "$hook" "$state/hook.new"
        awk -v managed="$line" '$0 != managed' "$hook" > "$state/hook.new"
        mv -f "$state/hook.new" "$hook"
    fi
    if [ -e "$package/.desk-info-panel" ]; then rm -rf "$package"; fi
    if [ -d "$state/original" ]; then
        [ ! -e "$package" ] || fail '时钟目录已被其他程序替换，备份仍保存在设备。'
        mv "$state/original" "$package"
    fi
    if [ "$(cat "$state/baseline")" = existing ]; then
        [ -d "$package" ] || fail '原时钟目录缺失，已保留恢复记录。'
    fi
    rm -rf "$state"
    sync
    echo '安装前的目录和开机方式已恢复。请正常重启设备。'
    ;;
install)
    [ -x "$root/xwebd" ] && [ -x "$root/boot_watchdog.sh" ] && [ -f "$hook" ] &&
        [ -r /tmp/sair_state.json ] || fail '请先用小智控制台初始化设备、部署助手，并等待助手启动。'
    [ ! -e "$state/pending" ] || fail '上次操作中断，请先恢复安装前版本。'
    res=/usr/local/resource/launcher/s800480_style_1
    if [ "$(digest "$res/launcher.res")" = a94a465260f88f822f66dacc2e83e6c2 ] &&
       [ "$(digest "$res/launcher_zh_CN.str")" = 2c0c765b4d7d8ae1563106dce0e3cb83 ]; then
        # Select before writing. An unreadable or overlaid executable is not a new build.
        pid=$(pidof launcher | awk 'NF == 1 {print $1}')
        [ -n "$pid" ] && [ -x /usr/bin/launcher ] && [ -s /usr/bin/launcher ] &&
            cmp -s /usr/bin/launcher "/proc/$pid/exe" ||
            fail '无法确认当前运行的桌面，请等原厂桌面启动后重试。'
        awk '$2 == "/usr/bin/launcher" {exit 1}' /proc/mounts ||
            fail '无法确认原厂桌面，请检查是否有其他桌面正在接管。'
        stock=$(digest /usr/bin/launcher)
        [ "${#stock}" -eq 32 ] || fail '无法读取原厂桌面校验值。'
        case "$stock" in
            *[!0-9a-f]*) fail '原厂桌面校验值无效。' ;;
            53896a492dba21bf0e6471239eb78777) variant=stable ;;
            e68708ccad6b55ed3174b03dc37830db) fail '检测到时钟程序，请先恢复原厂桌面。' ;;
            *) variant=compat ;;
        esac
    else
        accepted && cmp -s /usr/bin/launcher "$runtime/run-launcher" &&
            cmp -s "$res/launcher.res" "$runtime/launcher.res" &&
            cmp -s "$res/launcher_zh_CN.str" "$runtime/launcher_zh_CN.str" ||
            fail '桌面资源或正在运行的桌面与本版本不匹配。'
        # Bind mounts hide the stock files. Retain the verified running variant.
        if cmp -s "$runtime/guard" "$stage/guard"; then
            variant=stable
        elif cmp -s "$runtime/guard" "$stage/guard.compat"; then
            variant=compat
        else
            fail '无法识别当前时钟版本，请先恢复原厂桌面再安装。'
        fi
    fi
    case "$variant" in
        stable) suffix=''; label='正式版' ;;
        compat) suffix=.compat; label='兼容测试版' ;;
    esac
    mode=hook
    if [ -e "$root/start_desk.sh" ]; then
        [ -d "$package" ] && cmp -s "$stage/start-desk.sh" "$root/start_desk.sh" ||
            fail '设备已有不同的桌面启动脚本，请使用手动部署方式。'
        mode=legacy
    elif ! grep -Fxq "$line" "$hook"; then
        last=$(awk 'NF && $1 !~ /^#/ { last=$0 } END { print last }' "$hook")
        [ "$last" = '/var/upgrade/boot_watchdog.sh' ] &&
            ! grep -Eq 'start_desk|start-desk|desk-clock-standalone' "$hook" ||
            fail '设备使用自定义开机脚本，请使用手动部署方式。'
    fi
    if [ -e "$state/baseline" ]; then
        [ -f "$package/.desk-info-panel" ] || fail '现有时钟目录已变化，请先恢复。'
    elif [ -e "$package/.desk-info-panel" ]; then fail '缺少原安装记录，请使用手动恢复方式。'; fi
    [ ! -e "$package" ] || [ -d "$package" ] || fail '时钟路径被其他文件占用。'
    mkdir -p "$state"
    # Discard only unpublished staging files from a previously failed copy.
    rm -rf "$state/new"
    rm -f "$state/hook.new"
    available=$(df -k "$root" | awk 'END {print $(NF-2)}')
    needed=$(du -sk "$stage" | awk '{print $1 + 128}')
    [ "$available" -ge "$needed" ] || fail '设备可写区空间不足，原时钟仍可使用。'
    mkdir "$state/new"
    for f in $names start-desk.sh MD5SUMS; do
        case "$f" in
            guard|MD5SUMS) cp "$stage/$f$suffix" "$state/new/$f" ;;
            *) cp "$stage/$f" "$state/new/$f" ;;
        esac
    done
    (cd "$state/new" && md5sum -c MD5SUMS)
    chmod 755 "$state/new/guard" "$state/new/run-launcher" "$state/new/launcher" \
        "$state/new/desk-info-weather" "$state/new/control" "$state/new/start-desk.sh"
    echo "$variant" > "$state/new/.desk-info-panel"
    if [ "$mode" = hook ] && ! grep -Fxq "$line" "$hook"; then
        cp -p "$hook" "$state/hook.new"
        if [ -n "$(tail -c 1 "$hook")" ]; then printf '\n' >> "$state/hook.new"; fi
        printf '%s\n' "$line" >> "$state/hook.new"
    fi
    if [ ! -f "$state/baseline" ]; then
        if [ -d "$package" ]; then echo existing; else echo absent; fi > "$state/baseline.new"
        mv "$state/baseline.new" "$state/baseline"
    fi
    touch "$state/pending"
    sync
    if [ -f "$package/.desk-info-panel" ]; then mv "$package" "$state/old"
    elif [ -d "$package" ]; then mv "$package" "$state/original"; fi
    mv "$state/new" "$package"
    if [ -f "$state/hook.new" ]; then mv "$state/hook.new" "$hook"; fi
    echo "$mode" > "$state/managed"
    sync
    rm -rf "$state/old" "$state/pending"
    sync
    echo "已自动选择${label}，安装包已校验并写入。请正常重启设备，等待助手空闲后点「检查运行状态」。"
    ;;
*) fail '未知操作。';;
esac

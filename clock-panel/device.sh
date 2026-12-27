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
ai_line='[ -x /var/upgrade/.desk-info-panel-v1/voice-guard.sh ] && /var/upgrade/.desk-info-panel-v1/voice-guard.sh # desk-info-voice'
voice=$root/sair
voice_sum=dd030d83a19c3c81cbbced502d0f1a2b
names='guard run-launcher launcher launcher.res launcher_zh_CN.str control'
legacy=$root/start_desk.sh
oldboot=eb2a6b5e4ecf2282d6dd67a06e0932c2
native_voice() {
    vpid=$(pidof sair | awk 'NF == 1 {print $1}')
    [ -n "$vpid" ] && [ -n "$(pidof manager)" ] &&
        [ ! -e "$root/sair" ] && [ ! -e "$root/xwebd" ] &&
        [ ! -e "$root/boot_watchdog.sh" ] && [ ! -e /tmp/sair_state.json ] &&
        [ "$(readlink "/proc/$vpid/exe")" = /usr/bin/sair ] &&
        cmp -s /usr/bin/sair "/proc/$vpid/exe"
}
factory_hook() {
    printf '#!/bin/sh\n%s\n' "$line"
}
ai_hook() {
    printf '#!/bin/sh\n%s\n%s\n' "$ai_line" "$line"
}
check_voice() {
    [ "$(cat "$state/voice.md5")" = "$voice_sum" ] &&
        [ ! -L "$voice" ] && [ -f "$voice" ] && [ "$(digest "$voice")" = "$voice_sum" ] ||
        fail '小智语音文件已变化，保留现有程序和备份，停止操作。'
}
fail() { echo "$*" >&2; exit 1; }
digest() { md5sum "$1" | cut -d ' ' -f1; }
accepted() {
    [ -f "$runtime/accepted" ] && [ ! -e "$runtime/finished" ] &&
    [ ! -e "$runtime/recovery-needed" ] && grep -q 'Standalone desktop started' "$log" &&
    [ -n "$(pidof sair)" ] && grep -q '/libclockcard.so' "/proc/$(pidof launcher)/maps"
}
if [ "$action" = status ]; then
    if [ -e "$state/pending" ]; then fail '上次操作中断。请点「恢复安装前版本」，再重新安装。'; fi
    if [ -e "$state/voice-disabled" ]; then fail '连续三次未能正常启动，已暂停小智和时钟。请恢复安装前版本。'; fi
    if [ -f "$state/voice.md5" ]; then check_voice; echo '已安装小智 AI 4.1.5，首次使用请查看 AI 激活码。'; fi
    if [ ! -d "$package" ]; then echo '设备上没有独立时钟包。'; exit 0; fi
    if [ -f "$state/legacy.installed" ]; then
        cmp -s "$legacy" "$state/legacy.installed" || fail '设备开机脚本已变化。'
    fi
    if [ ! -e "$state/managed" ]; then echo '检测到已有时钟目录，来自手动安装。'; fi
    if [ -f "$state/managed" ] && [ "$(cat "$state/managed")" != legacy ] &&
       ! grep -Fxq "$line" "$hook"; then fail '开机入口已变更，请重新安装。'; fi
    case "$(cat "$package/.desk-info-panel" 2>/dev/null || true)" in
        stable) echo '已安装正式版保护脚本。' ;;
        compat) echo '已安装兼容测试版保护脚本。' ;;
    esac
    if accepted; then
        for f in $names; do
            cmp -s "$package/$f" "$runtime/$f" || fail '运行文件与安装包不同，请正常重启后再检查。'
        done
        if [ ! -f "$package/RUNTIME" ]; then
            echo '检测到旧版时钟，点「只装或更新桌面」升级。'
            exit 0
        fi
        (cd "$package" && md5sum -c MD5SUMS >/dev/null) &&
        (cd "$runtime" && md5sum -c "$package/RUNTIME" >/dev/null) &&
        cmp -s "$runtime/desk-web" "$package/desk-web" ||
            fail '新版运行文件校验未通过，请正常重启后再检查。'
        if [ -f "$package/.factory-voice" ]; then
            native_voice || fail '原厂语音状态发生变化，请检查助手配置。'
            echo '保留原厂语音。'
        else
            [ -r /tmp/sair_state.json ] || fail '小智助手未就绪。'
        fi
        webpid=$(pidof desk-web | awk 'NF == 1 {print $1}')
        [ -n "$webpid" ] && cmp -s "$runtime/desk-web" "/proc/$webpid/exe" ||
            fail '桌面正在运行，手机服务尚未启动，请稍后再检查。'
        echo '已验证，新版桌面和手机服务已启动，天气程序校验通过。点时间可换款，左滑进入应用页。'
    else
        echo '尚未确认时钟启动。请正常重启，等助手空闲约两分钟，再检查。'
        if [ -f "$log" ]; then tail -n 5 "$log"; fi
    fi
    exit 0
fi

[ ! -L "$hook" ] && [ ! -L "$package" ] && [ ! -L "$root/desk-mobile" ] &&
[ ! -L "$legacy" ] && [ ! -L "$state" ] || fail '启动文件、安装记录或桌面目录使用了符号链接，停止操作。'
staging=0
lock=/tmp/.desk-info-panel-lock
mkdir "$lock" || fail '另一项操作正在进行。若电脑意外断开，请重启设备后恢复。'
cleanup() {
    if [ "$staging" = 1 ] && [ ! -e "$state/pending" ]; then
        rm -rf "$state/new" "$state/hook.new" "$state/sair.new" "$state/guard.new"
    fi
    rmdir "$lock"
}
trap cleanup EXIT
case "$action" in
restore)
    [ -f "$state/baseline" ] || fail '设备上没有本安装器创建的备份。'
    if [ -f "$state/legacy.original" ]; then
        cmp -s "$state/legacy.original" "$legacy" ||
        cmp -s "$state/legacy.installed" "$legacy" ||
            fail '原有开机脚本已被修改，保留备份并停止恢复。'
    fi
    remove_voice=0
    if [ -f "$state/voice.md5" ] && { [ -e "$voice" ] || [ -L "$voice" ]; }; then
        check_voice
        remove_voice=1
    fi
    touch "$state/pending"
    if [ "$remove_voice" = 1 ]; then mv "$voice" "$state/voice-removed"; fi
    if [ -f "$state/legacy.original" ]; then
        cp -p "$state/legacy.original" "$state/legacy.new"
        mv -f "$state/legacy.new" "$legacy"
    fi
    if [ -f "$state/created-hook" ] && [ -f "$hook" ] &&
       { factory_hook | cmp -s - "$hook" || ai_hook | cmp -s - "$hook"; }; then
        rm -f "$hook"
    elif [ -f "$hook" ] && { grep -Fxq "$line" "$hook" || grep -Fxq "$ai_line" "$hook"; }; then
        cp -p "$hook" "$state/hook.new"
        awk -v managed="$line" -v ai="$ai_line" '$0 != managed && $0 != ai' "$hook" > "$state/hook.new"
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
install|install-ai)
    voice_mode=assistant
    add_voice=0
    if [ -f "$state/voice.md5" ]; then
        check_voice
        [ -f "$state/created-hook" ] && ai_hook | cmp -s - "$hook" ||
            fail '小智启动脚本已被修改，停止安装。'
        voice_mode=bundled
    elif native_voice; then
        voice_mode=factory
        if [ -e "$hook" ]; then
            [ -f "$state/created-hook" ] && factory_hook | cmp -s - "$hook" ||
                fail '检测到已有自定义开机脚本，停止安装并保留原文件。'
        fi
        [ ! -e "$legacy" ] || fail '检测到其他桌面启动脚本。'
        if [ "$action" = install-ai ]; then
            [ ! -L "$voice" ] && [ ! -e "$voice" ] || fail '已有语音文件，停止安装。'
            voice_mode=bundled
            add_voice=1
        fi
    else
        [ "$action" != install-ai ] || fail '已有助手或未确认原厂语音。已安装小智请选「只装或更新桌面」。'
        [ -x "$root/xwebd" ] && [ -x "$root/boot_watchdog.sh" ] && [ -f "$hook" ] &&
            [ -r /tmp/sair_state.json ] && [ -n "$(pidof sair)" ] ||
            fail '未确认原厂语音或小智助手。请等待开机完成，已部署小智的设备请检查初始化和助手状态。'
    fi
    [ -d "$root/desk-mobile" ] || [ ! -e "$root/desk-mobile" ] || fail '手机配置路径已被占用。'
    command -v gzip >/dev/null && command -v start-stop-daemon >/dev/null ||
        fail '固件缺少桌面所需的系统工具。'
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
        if cmp -s "$runtime/guard" "$stage/guard" || cmp -s "$runtime/guard" "$stage/guard.factory"; then
            variant=stable
        elif cmp -s "$runtime/guard" "$stage/guard.compat" || cmp -s "$runtime/guard" "$stage/guard.compat.factory"; then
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
    if [ "$voice_mode" = factory ]; then
        mode=factory
        suffix="$suffix.factory"
    elif [ "$voice_mode" = bundled ]; then
        mode=bundled
    elif [ -e "$legacy" ]; then
        [ -d "$package" ] && [ ! -L "$legacy" ] && {
            [ "$(digest "$legacy")" = "$oldboot" ] ||
            cmp -s "$stage/start-desk.sh" "$legacy" ||
            cmp -s "$state/legacy.installed" "$legacy"
        } || fail '设备已有不同的桌面启动脚本，停止安装。'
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
    staging=1
    # Discard only unpublished staging files from a previously failed copy.
    rm -rf "$state/new"
    rm -f "$state/hook.new"
    available=$(df -k "$root" | awk 'END {print $(NF-2)}')
    needed=$(du -sk "$stage" | awk '{print $1 + 256}')
    [ "$available" -ge "$needed" ] || fail '设备可写区空间不足，原时钟仍可使用。'
    mkdir "$state/new"
    for f in $names mobile.gz weather.gz index.html desk-web RUNTIME start-desk.sh MD5SUMS; do
        case "$f" in
            guard|MD5SUMS) cp "$stage/$f$suffix" "$state/new/$f" ;;
            *) cp "$stage/$f" "$state/new/$f" ;;
        esac
    done
    (cd "$state/new" && md5sum -c MD5SUMS)
    chmod 755 "$state/new/guard" "$state/new/run-launcher" "$state/new/launcher" \
        "$state/new/desk-web" "$state/new/control" "$state/new/start-desk.sh"
    if [ "$voice_mode" = factory ]; then touch "$state/new/.factory-voice"; fi
    echo "$variant" > "$state/new/.desk-info-panel"
    if [ "$add_voice" = 1 ]; then
        cp "$stage/sair" "$state/sair.new"
        [ "$(digest "$state/sair.new")" = "$voice_sum" ] || fail '小智语音校验失败。'
        chmod 755 "$state/sair.new"
    fi
    if [ "$mode" = bundled ]; then
        cp "$stage/voice-guard.sh" "$state/guard.new"
            [ "$(digest "$state/guard.new")" = "$(cat "$stage/voice-guard.md5")" ] ||
            fail '小智语音或启动保护脚本校验失败。'
        chmod 755 "$state/guard.new"
        if [ "$add_voice" = 0 ]; then
            [ ! -L "$state/voice-guard.sh" ] && {
                [ "$(digest "$state/voice-guard.sh")" = 2d37fd17fdd4c2537eac8e5273769f49 ] ||
                cmp -s "$state/guard.new" "$state/voice-guard.sh"
            } || fail '小智保护脚本已被修改，保留现有版本。'
        fi
    fi
    if [ "$mode" = factory ] || [ "$mode" = bundled ]; then
        if [ "$mode" = bundled ]; then ai_hook; else factory_hook; fi > "$state/hook.new"
        chmod 755 "$state/hook.new"
        touch "$state/created-hook"
    elif [ "$mode" = legacy ]; then
        if [ ! -f "$state/legacy.original" ]; then
            cp -p "$legacy" "$state/legacy.copy"
            mv "$state/legacy.copy" "$state/legacy.original"
        fi
        cp -p "$state/new/start-desk.sh" "$state/legacy.new"
        cp -p "$state/legacy.new" "$state/legacy.installed"
    elif ! grep -Fxq "$line" "$hook"; then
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
    if [ "$mode" = bundled ]; then
        if [ "$add_voice" = 0 ] && ! cmp -s "$state/guard.new" "$state/voice-guard.sh"; then
            rm -f "$state/short-boots"
        fi
        mv "$state/guard.new" "$state/voice-guard.sh"
    fi
    if [ "$add_voice" = 1 ]; then
        echo "$voice_sum" > "$state/voice.md5"
    fi
    if [ -f "$state/hook.new" ]; then mv "$state/hook.new" "$hook"; fi
    if [ "$mode" = legacy ]; then mv "$state/legacy.new" "$legacy"; fi
    if [ "$add_voice" = 1 ]; then
        [ ! -L "$voice" ] && [ ! -e "$voice" ] || fail '语音路径已变化，请检查设备。'
        mv "$state/sair.new" "$voice"
    fi
    echo "$mode" > "$state/managed"
    sync
    rm -rf "$state/old" "$state/pending"
    sync
    if [ "$mode" = factory ]; then echo "已保留原厂语音，不安装小智助手。"; fi
    if [ "$mode" = bundled ]; then echo "小智 AI 4.1.5 已就位。首次使用请重启联网，再查看 AI 激活码并绑定。"; fi
    echo "已自动选择${label}保护脚本，安装包已校验并写入。请正常重启设备，等待约两分钟后点「检查运行状态」。"
    ;;
*) fail '未知操作。';;
esac

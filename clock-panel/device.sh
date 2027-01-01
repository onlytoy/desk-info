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
voice_sum=1c72e43e635338c1010cac8050341df3
voice_version=4.0.7-desk5
names='guard run-launcher launcher launcher.res launcher_zh_CN.str control'
legacy=$root/start_desk.sh
oldboot=eb2a6b5e4ecf2282d6dd67a06e0932c2
# The reviewed three-page manual overlay has a different, known boot script.
manualboot=884b22809e28be4746c1000d87a8aaaf
manual_line='[ ! -x /var/upgrade/start_desk.sh ] || /var/upgrade/start_desk.sh &'
manual_overlay() {
    [ "$(digest "$legacy")" = "$manualboot" ] &&
        grep -Fxq "$manual_line" "$hook" &&
        [ ! -f "$state/baseline" ] && [ ! -e "$root/desk-mobile/disabled" ] || return 1
    for f in $names; do
        [ ! -L "$package/$f" ] && stage_matches "$package/$f" "$f" || return 1
    done
    [ -s "$package/libclockcard.so" ] && [ -s "$package/desk-info-weather" ]
}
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
    case "$(cat "$state/voice.md5")" in
        dd030d83a19c3c81cbbced502d0f1a2b) voice_sum=dd030d83a19c3c81cbbced502d0f1a2b; voice_version=4.1.5 ;;
        1c72e43e635338c1010cac8050341df3) voice_version=4.0.7-desk5 ;;
        *) fail '小智安装记录无法识别，已保留原程序。' ;;
    esac
    [ ! -L "$voice" ] && [ -f "$voice" ] && [ "$(digest "$voice")" = "$voice_sum" ] ||
        fail '小智语音文件已变化，保留现有程序和备份，停止操作。'
}
fail() {
    if [ "$checking" = 1 ]; then echo "ZB reason $*"; else echo "$*" >&2; fi
    exit 1
}
digest() { md5sum "$1" | cut -d ' ' -f1; }
accepted() {
    [ -f "$runtime/accepted" ] && [ ! -e "$runtime/finished" ] &&
    [ ! -e "$runtime/recovery-needed" ] && grep -q 'Standalone desktop started' "$log" &&
    [ -n "$(pidof sair)" ] && grep -q '/libclockcard.so' "/proc/$(pidof launcher)/maps"
}
checking=0
stage_matches() {
    if [ "$checking" = 0 ]; then
        cmp -s "$1" "$stage/$2"
    else
        [ -f "$1" ] && [ "$(digest "$1")" = "$(awk -v f="$2" '$1==f {print $2}' "$stage/manifest")" ]
    fi
}
check_paths() {
    [ ! -L "$hook" ] && [ ! -L "$package" ] && [ ! -L "$root/desk-mobile" ] &&
    [ ! -L "$legacy" ] && [ ! -L "$state" ] || fail '启动文件、安装记录或桌面目录使用了符号链接，停止操作。'
}
preflight() {
    [ -d "$root" ] && [ -w "$root" ] || fail '找不到可写的升级分区，请检查系统版本。'
    [ ! -e "$state/voice-disabled" ] || fail '小智和时钟已暂停，请先恢复安装前版本。'
    voice_mode=assistant
    add_voice=0
    if [ -f "$state/voice.md5" ]; then
        check_voice
        [ -f "$state/created-hook" ] && ai_hook | cmp -s - "$hook" ||
            fail '小智启动脚本已被修改，停止安装。'
        voice_mode=bundled
        if [ "$action" = install-ai ] && [ "$voice_version" = 4.1.5 ]; then
            fail '检测到旧包安装的小智 4.1.5，请选「只装或更新桌面」保留现有助手。'
        fi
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
    command -v gzip >/dev/null && command -v tar >/dev/null && command -v start-stop-daemon >/dev/null ||
        fail '固件缺少桌面所需的系统工具。'
    [ ! -e "$state/pending" ] || fail '上次操作中断，请先恢复安装前版本。'
    if [ "$voice_mode" = bundled ] && [ "$add_voice" = 0 ]; then
        [ ! -L "$state/voice-guard.sh" ] && {
            [ "$(digest "$state/voice-guard.sh")" = 2d37fd17fdd4c2537eac8e5273769f49 ] ||
            [ "$(digest "$state/voice-guard.sh")" = cd58735360a949f09b60a253f74ae330 ] ||
            stage_matches "$state/voice-guard.sh" voice-guard.sh
        } || fail '小智保护脚本已被修改，保留现有版本。'
    fi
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
        if stage_matches "$runtime/guard" "guard" || stage_matches "$runtime/guard" "guard.factory"; then
            variant=stable
        elif stage_matches "$runtime/guard" "guard.compat" || stage_matches "$runtime/guard" "guard.compat.factory"; then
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
            manual_overlay ||
            stage_matches "$legacy" start-desk.sh ||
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
    available=$(df -k "$root" | awk 'END {print $(NF-2)}')
    if [ "$checking" = 1 ]; then
        if [ "$action" = install-ai ]; then include_voice=1; else include_voice=0; fi
        stage_kb=$(awk -v ai="$include_voice" '$1!="sair" || ai {total+=$3} END {print total+4}' "$stage/manifest")
    else
        stage_kb=$(du -sk "$stage" | awk '{print $1}')
    fi
    needed=$((stage_kb+256))
    # VFAT has no hard links. On a recognized manual installation only,
    # reference byte-identical immutable assets in place. Never move preferences.
    shared=""
    if [ "$mode" = legacy ] && { [ "$(digest "$legacy")" = "$manualboot" ] ||
            { [ -f "$state/legacy.original" ] && [ "$(digest "$state/legacy.original")" = "$manualboot" ]; }; }; then
        for f in mobile.gz weather.gz pods.tgz launcher launcher.res; do
            case "$f" in
                launcher|launcher.res)
                    # Only an earlier completed USB migration has a stable original directory.
                    [ -f "$state/managed" ] && [ ! -L "$state/original" ] || continue
                    src="$state/original/$f" ;;
                *) src="$root/desk-mobile/$f" ;;
            esac
            [ -f "$src" ] && [ ! -L "$src" ] && stage_matches "$src" "$f" || continue
            shared="$shared $src"
            if [ "$checking" = 1 ]; then
                size=$(awk -v f="$f" '$1==f {print $3}' "$stage/manifest")
            else
                size=$(du -k "$stage/$f" | awk '{print $1}')
            fi
            needed=$((needed-size))
        done
        if [ -n "$shared" ]; then echo '已校验相同资源，原位复用并保留原启动脚本备份。'; fi
    fi
    if [ "$checking" = 1 ]; then
        echo "ZB space $available $needed $stage_kb"
        tmp_free=$(df -k /tmp | awk 'END {print $(NF-2)}')
        [ "$tmp_free" -ge "$stage_kb" ] || fail '临时空间不足，请正常重启后再检测。'
    fi
    [ "$available" -ge "$needed" ] || fail '设备可写区空间不足，原时钟仍可使用。'
}
# With "inspect" the only files staged are this script and a size/digest manifest.
# No lock, persistent writes, process changes, cleanup of old files or installation.
if [ "$action" = inspect ]; then
    checking=1
    [ -s "$stage/manifest" ] || exit 1
    echo "ZB begin"
    echo "ZB arch $(uname -m)"
    echo "ZB kernel $(uname -r | cut -d- -f1)"
    echo "ZB screen $(cat /sys/class/graphics/fb0/virtual_size 2>/dev/null || true)"
    echo "ZB free $(df -k "$root" 2>/dev/null | awk 'END {print $(NF-2)}')"
    echo "ZB tmp $(df -k /tmp | awk 'END {print $(NF-2)}')"
    for tool in md5sum awk grep cmp cut pidof readlink df du tar gzip start-stop-daemon mount umount seq; do
        command -v "$tool" >/dev/null 2>&1 || echo "ZB missing $tool"
    done
    for proc in launcher manager sair; do
        if [ -n "$(pidof "$proc" 2>/dev/null)" ]; then echo "ZB running $proc"; fi
    done
    if [ -e "$runtime/accepted" ] && [ ! -e "$runtime/finished" ]; then
        echo "ZB desktop clock"
        if accepted && stage_matches "$package/RUNTIME" RUNTIME &&
           stage_matches "$package/start-desk.sh" start-desk.sh &&
           (cd "$runtime" && md5sum -c "$package/RUNTIME" >/dev/null 2>&1); then
            echo "ZB runtime current"
        fi
    elif grep -q ' /usr/bin/launcher ' /proc/mounts; then
        echo "ZB desktop mounted"
    else
        echo "ZB desktop system"
    fi
    if [ -e "$state/voice.md5" ]; then echo "ZB voice bundled"
    elif native_voice; then echo "ZB voice factory"
    elif [ -r /tmp/sair_state.json ]; then echo "ZB voice assistant"
    else echo "ZB voice unknown"; fi
    for file in /usr/bin/launcher /usr/local/resource/launcher/s800480_style_1/launcher.res /usr/local/resource/launcher/s800480_style_1/launcher_zh_CN.str; do
        if [ -f "$file" ] && [ -r "$file" ]; then
            echo "ZB file ${file##*/} $(digest "$file") $(wc -c < "$file" | awk '{print $1}')"
        fi
    done
    for kind in install install-ai; do
        echo "ZB check $kind"
        (
            action=$kind
            check_paths
            [ ! -e /tmp/.desk-info-panel-lock ] || fail '另一项操作正在进行。若电脑意外断开，请重启设备后恢复。'
            preflight
            echo "ZB pass $variant $voice_mode"
        ) || echo "ZB blocked"
    done
    echo "ZB end"
    exit 0
fi
if [ "$action" = status ]; then
    if [ -e "$state/pending" ]; then fail '上次操作中断。请点「恢复安装前版本」，再重新安装。'; fi
    if [ -e "$state/voice-disabled" ]; then fail '连续三次未能正常启动，已暂停小智和时钟。请恢复安装前版本。'; fi
    if [ -f "$state/voice.md5" ]; then check_voice; echo "已安装小智 AI $voice_version，首次使用请查看 AI 激活码。"; fi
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
            source_file=$package/$f
            case "$f" in
                launcher|launcher.res)
                    if grep -Fxq "$(digest "$runtime/$f")  $state/original/$f" "$package/MD5SUMS" 2>/dev/null; then
                        source_file=$state/original/$f
                    fi ;;
            esac
            cmp -s "$source_file" "$runtime/$f" || fail '运行文件与安装包不同，请正常重启后再检查。'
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
        if [ -f "$package/desk-musicd" ]; then
            cmp -s "$runtime/desk-musicd" "$package/desk-musicd" ||
                fail '音乐组件版本已变化，请重启后检查。'
            for service in desk-musicd podsync; do
                found=0
                for p in $(pidof "$service" || true); do
                    case "$service" in
                        desk-musicd) executable=$runtime/desk-musicd ;;
                        podsync) executable=/tmp/desk-pods/podsync ;;
                    esac
                    if cmp -s "$executable" "/proc/$p/exe"; then found=1; break; fi
                done
                [ "$found" = 1 ] || fail "桌面已启动，$service 尚未就绪，请稍后再检查。"
            done
            echo '已验证，三页桌面、音乐、播客和手机管理已启动。左滑进入应用页。'
        else
            echo '已验证旧版桌面，点「只装或更新桌面」升级。'
        fi
    else
        if [ "$(cat /sys/class/android_usb/android0/state 2>/dev/null || true)" = CONFIGURED ] &&
           grep -q mass_storage /sys/class/android_usb/android0/functions 2>/dev/null &&
           [ ! -d "$runtime" ] && grep -q 'Waiting for USB transfer' "$log" 2>/dev/null; then
            echo '正在等待退出 USB 传输模式。安全弹出磁盘并拔下数据线，保持开机，等时钟出现后再连接检查。'
            exit 0
        fi
        echo '尚未确认时钟启动。请正常重启，等助手空闲约两分钟，再检查。'
        if [ -f "$log" ]; then tail -n 5 "$log"; fi
    fi
    exit 0
fi

check_paths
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
    preflight
    mkdir -p "$state"
    staging=1
    # Discard only unpublished staging files from a previously failed copy.
    rm -rf "$state/new"
    rm -f "$state/hook.new"
    mkdir "$state/new"
    for f in $names mobile.gz weather.gz index.html desk-web desk-musicd pods.tgz PODS RUNTIME start-desk.sh MD5SUMS; do
        if [ -n "$shared" ]; then
            case "$shared " in *"/$f "*) continue ;; esac
            if [ "$f" = MD5SUMS ]; then
                awk -v paths="$shared" '
                    BEGIN { n=split(paths,p," "); for(i=1;i<=n;i++) {
                        name=p[i]; sub(/^.*\//,"",name); path[name]=p[i]
                    } }
                    $2 in path { print $1 "  " path[$2]; next }
                    { print }
                ' "$stage/MD5SUMS$suffix" > "$state/new/MD5SUMS"
                continue
            fi
        fi
        case "$f" in
            guard|MD5SUMS) cp "$stage/$f$suffix" "$state/new/$f" ;;
            *) cp "$stage/$f" "$state/new/$f" ;;
        esac
    done
    (cd "$state/new" && md5sum -c MD5SUMS)
    if [ -f "$state/new/launcher" ]; then chmod 755 "$state/new/launcher"; fi
    chmod 755 "$state/new/guard" "$state/new/run-launcher" \
        "$state/new/desk-web" "$state/new/desk-musicd" "$state/new/control" "$state/new/start-desk.sh"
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
    if [ "$mode" = bundled ]; then echo "小智 AI $voice_version 已就位。首次使用请重启联网，再查看 AI 激活码并绑定。"; fi
    echo "已自动选择${label}保护脚本，安装包已校验并写入。请安全弹出磁盘、拔下电脑数据线后正常重启，等时钟出现再接线，点「检查运行状态」。"
    ;;
*) fail '未知操作。';;
esac

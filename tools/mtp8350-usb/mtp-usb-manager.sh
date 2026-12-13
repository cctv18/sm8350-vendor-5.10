#!/system/bin/sh
# MTP8350 5.10 GKI USB composition: diag + 2x gser + adb + optional MTP.
#
# The 5.10 GKI tree lacks the vendor cser/gsi gadget functions.  Keep the
# proven diag/gser/adb layout and append ffs.mtp as a fifth function.  If the
# five-function composition cannot bind, fall back to the proven four-function
# layout so ADB and diag survive every boot.

LOG=/data/adb/mtp8350-usb-5.10.log
SNAP=/data/adb/mtp8350-usb-snapshot
G=/config/usb_gadget/g1
C=$G/configs/b.1
TAG=mtp-usb-5.10

log() {
    ts=$(date '+%Y-%m-%d %H:%M:%S')
    echo "$ts $*" >> "$LOG" 2>/dev/null
    echo "<6>$TAG: $*" > /dev/kmsg 2>/dev/null
}

fail() {
    log "FAIL: $*"
    echo "$*" > /data/adb/mtp8350-usb-5.10.fail 2>/dev/null
}

case "$(uname -r)" in
    5.10.*) ;;
    *) exit 0 ;;
esac

if [ -d "$G/functions/cser.dun.0" ] || [ -d "$G/functions/gsi.rmnet" ]; then
    log "vendor cser/gsi present; not 5.10 GKI, skip"
    exit 0
fi

i=0
while [ "$(getprop sys.boot_completed)" != "1" ] && [ "$i" -lt 180 ]; do
    sleep 1
    i=$((i + 1))
done
[ "$(getprop sys.boot_completed)" = "1" ] || { fail "boot_completed timeout"; exit 1; }

i=0
while [ "$(getprop sys.usb.ffs.ready)" != "1" ] && [ "$i" -lt 90 ]; do
    sleep 1
    i=$((i + 1))
done

sleep 10

UDC=$(ls /sys/class/udc 2>/dev/null | head -n 1)
[ -n "$UDC" ] || { fail "no UDC in /sys/class/udc"; exit 4; }

for n in 0 1; do
    if [ ! -d "$G/functions/gser.gs$n" ]; then
        mkdir "$G/functions/gser.gs$n" || { fail "mkdir gser.gs$n failed"; exit 5; }
    fi
done

rm -rf "$SNAP"
mkdir -p "$SNAP" || { fail "mkdir snapshot failed"; exit 6; }
for n in 1 2 3 4 5 6 7 8 9; do
    if [ -L "$C/f$n" ]; then
        readlink "$C/f$n" > "$SNAP/f$n" 2>/dev/null
    fi
done
cat "$G/UDC" > "$SNAP/UDC" 2>/dev/null
cat "$G/idVendor" > "$SNAP/idVendor" 2>/dev/null
cat "$G/idProduct" > "$SNAP/idProduct" 2>/dev/null
cat "$C/strings/0x409/configuration" > "$SNAP/configuration" 2>/dev/null
CFGFS=$(getprop sys.usb.configfs)
CFG=$(getprop sys.usb.config)
STATE=$(getprop sys.usb.state)
echo "$CFGFS" > "$SNAP/sys.usb.configfs"
echo "$CFG" > "$SNAP/sys.usb.config"
echo "$STATE" > "$SNAP/sys.usb.state"

log "start udc=$UDC cfgfs=$CFGFS cfg=$CFG state=$STATE ffs=$(getprop sys.usb.ffs.ready) adbd=$(getprop init.svc.adbd)"
log "links before: $(for n in 1 2 3 4 5 6 7 8 9; do [ -L "$C/f$n" ] && printf 'f%s=%s ' "$n" "$(readlink "$C/f$n")"; done)"

setprop sys.usb.configfs 0

stop_adbd() {
    setprop ctl.stop adbd 2>/dev/null
    i=0
    while [ "$(getprop init.svc.adbd)" = "running" ] && [ "$i" -lt 20 ]; do
        sleep 1
        i=$((i + 1))
    done
    if [ "$(getprop init.svc.adbd)" = "running" ]; then
        log "adbd still running after ctl.stop"
    else
        log "adbd stopped"
    fi
    setprop sys.usb.ffs.ready 0 2>/dev/null
    sleep 1
}

add_link() {
    n=$1
    target=$2
    out=$(ln -s "$target" "$C/f$n" 2>&1); rc=$?
    log "ln f$n rc=$rc target=$target out=$out link=$(readlink "$C/f$n" 2>/dev/null)"
    if [ "$rc" -ne 0 ]; then
        out=$(cd "$C" && ln -s "../../../../usb_gadget/g1/functions/$(basename "$target")" "f$n" 2>&1); rc=$?
        log "ln-relative f$n rc=$rc out=$out link=$(readlink "$C/f$n" 2>/dev/null)"
    fi
    [ "$rc" -eq 0 ]
}

build_links() {
    mode=$1
    out=$(echo "" > "$G/UDC" 2>&1); rc=$?
    log "unbind rc=$rc out=$out udc=$(cat "$G/UDC" 2>/dev/null) state=$(cat "/sys/class/udc/$UDC/state" 2>/dev/null)"
    sleep 1
    for n in 1 2 3 4 5 6 7 8 9; do
        if [ -L "$C/f$n" ] || [ -e "$C/f$n" ]; then
            out=$(rm -f "$C/f$n" 2>&1); rc=$?
            if [ -L "$C/f$n" ] || [ -e "$C/f$n" ]; then
                out2=$(unlink "$C/f$n" 2>&1); rc2=$?
                log "unlink f$n rm_rc=$rc rm_out=$out unlink_rc=$rc2 unlink_out=$out2"
            else
                log "rm f$n rc=$rc out=$out"
            fi
        fi
    done
    log "links cleared: $(for n in 1 2 3 4 5 6 7 8 9; do [ -L "$C/f$n" ] && printf 'f%s=%s ' "$n" "$(readlink "$C/f$n")"; done)"
    echo 0x05C6 > "$G/idVendor" 2>/dev/null
    echo 0x9091 > "$G/idProduct" 2>/dev/null
    if [ "$mode" = "mtp" ]; then
        echo "diag,adb,mtp" > "$C/strings/0x409/configuration" 2>/dev/null
    else
        echo "diag,adb" > "$C/strings/0x409/configuration" 2>/dev/null
    fi
    add_link 1 /config/usb_gadget/g1/functions/ffs.diag || return 11
    add_link 2 /config/usb_gadget/g1/functions/gser.gs0 || return 12
    add_link 3 /config/usb_gadget/g1/functions/gser.gs1 || return 13
    add_link 4 /config/usb_gadget/g1/functions/ffs.adb || return 14
    if [ "$mode" = "mtp" ]; then
        add_link 5 /config/usb_gadget/g1/functions/ffs.mtp || return 15
    fi
    return 0
}

start_adbd() {
    setprop ctl.start adbd 2>/dev/null
    i=0
    while [ "$i" -lt 60 ]; do
        if [ "$(getprop init.svc.adbd)" = "running" ] && [ "$(getprop sys.usb.ffs.ready)" = "1" ]; then
            pid=$(pidof adbd 2>/dev/null | awk '{print $1}')
            if [ -n "$pid" ] && ls -l "/proc/$pid/fd" 2>/dev/null | grep -q 'usb-ffs/adb/ep0' \
               && ls -l "/proc/$pid/fd" 2>/dev/null | grep -q 'usb-ffs/adb/ep1' \
               && ls -l "/proc/$pid/fd" 2>/dev/null | grep -q 'usb-ffs/adb/ep2'; then
                log "adbd ready pid=$pid ffs=$(getprop sys.usb.ffs.ready)"
                return 0
            fi
        fi
        sleep 1
        i=$((i + 1))
    done
    log "adbd ready timeout svc=$(getprop init.svc.adbd) ffs=$(getprop sys.usb.ffs.ready) pid=$(pidof adbd 2>/dev/null)"
    return 1
}

check_links() {
    mode=$1
    case "$(readlink "$C/f1" 2>/dev/null)" in */functions/ffs.diag) ;; *) return 21;; esac
    case "$(readlink "$C/f2" 2>/dev/null)" in */functions/gser.gs0) ;; *) return 22;; esac
    case "$(readlink "$C/f3" 2>/dev/null)" in */functions/gser.gs1) ;; *) return 23;; esac
    case "$(readlink "$C/f4" 2>/dev/null)" in */functions/ffs.adb) ;; *) return 24;; esac
    if [ "$mode" = "mtp" ]; then
        case "$(readlink "$C/f5" 2>/dev/null)" in */functions/ffs.mtp) ;; *) return 25;; esac
    else
        [ ! -e "$C/f5" ] || return 26
    fi
    return 0
}

bind_now() {
    mode=$1
    rc=0
    check_links "$mode" || rc=$?
    [ "$rc" -eq 0 ] || { log "pre-bind links invalid rc=$rc"; return "$rc"; }
    echo "$UDC" > "$G/UDC" || { log "write UDC failed"; return 31; }
    sleep 4
    log "udc_state=$(cat "/sys/class/udc/$UDC/state" 2>/dev/null) udc=$(cat "$G/UDC" 2>/dev/null) ffs=$(getprop sys.usb.ffs.ready)"
    return 0
}

restore_snapshot() {
    log "restoring snapshot"
    setprop ctl.stop adbd 2>/dev/null
    sleep 1
    echo "" > "$G/UDC" 2>/dev/null
    for n in 1 2 3 4 5 6 7 8 9; do
        rm -f "$C/f$n" 2>/dev/null
    done
    for n in 1 2 3 4 5 6 7 8 9; do
        if [ -f "$SNAP/f$n" ]; then
            ln -s "$(cat "$SNAP/f$n")" "$C/f$n" 2>/dev/null
        fi
    done
    [ -f "$SNAP/idVendor" ] && echo "$(cat "$SNAP/idVendor")" > "$G/idVendor" 2>/dev/null
    [ -f "$SNAP/idProduct" ] && echo "$(cat "$SNAP/idProduct")" > "$G/idProduct" 2>/dev/null
    [ -f "$SNAP/configuration" ] && echo "$(cat "$SNAP/configuration")" > "$C/strings/0x409/configuration" 2>/dev/null
    setprop sys.usb.configfs "$(cat "$SNAP/sys.usb.configfs" 2>/dev/null)" 2>/dev/null
    setprop ctl.start adbd 2>/dev/null
    sleep 3
    echo "$UDC" > "$G/UDC" 2>/dev/null
    log "restore done links=$(for n in 1 2 3 4 5 6 7 8 9; do [ -L "$C/f$n" ] && printf 'f%s=%s ' "$n" "$(readlink "$C/f$n")"; done) udc_state=$(cat "/sys/class/udc/$UDC/state" 2>/dev/null)"
}

try_mode() {
    mode=$1
    log "mode=$mode attempt"
    stop_adbd
    build_links "$mode"
    rc=$?
    log "build_links mode=$mode rc=$rc"
    if [ "$rc" -ne 0 ]; then
        return "$rc"
    fi
    if ! start_adbd; then
        return 41
    fi
    bind_now "$mode"
    rc=$?
    log "bind mode=$mode rc=$rc"
    sleep 5
    if check_links "$mode" && [ "$(cat "/sys/class/udc/$UDC/state" 2>/dev/null)" = "configured" ]; then
        log "OK mode=$mode links=$(for n in 1 2 3 4 5 6 7 8 9; do [ -L "$C/f$n" ] && printf 'f%s=%s ' "$n" "$(readlink "$C/f$n")"; done)"
        return 0
    fi
    log "post-bind check failed mode=$mode state=$(cat "/sys/class/udc/$UDC/state" 2>/dev/null) links=$(for n in 1 2 3 4 5 6 7 8 9; do [ -L "$C/f$n" ] && printf 'f%s=%s ' "$n" "$(readlink "$C/f$n")"; done)"
    return 42
}

if try_mode mtp; then
    setprop sys.usb.state "diag,serial_cdev,rmnet,adb,mtp" 2>/dev/null
    log "owned configfs=0 mode=mtp state=$(getprop sys.usb.state)"
elif try_mode legacy; then
    setprop sys.usb.state "diag,serial_cdev,rmnet,adb" 2>/dev/null
    log "owned configfs=0 mode=legacy state=$(getprop sys.usb.state)"
else
    fail "both compositions failed; restoring original"
    restore_snapshot
    exit 50
fi

i=0
while [ "$i" -lt 24 ]; do
    sleep 5
    if ! check_links "$mode"; then
        log "watchdog links changed at $((i * 5))s state=$(cat "/sys/class/udc/$UDC/state" 2>/dev/null) links=$(for n in 1 2 3 4 5 6 7 8 9; do [ -L "$C/f$n" ] && printf 'f%s=%s ' "$n" "$(readlink "$C/f$n")"; done)"
    fi
    i=$((i + 1))
done

log "done links=$(for n in 1 2 3 4 5 6 7 8 9; do [ -L "$C/f$n" ] && printf 'f%s=%s ' "$n" "$(readlink "$C/f$n")"; done) udc_state=$(cat "/sys/class/udc/$UDC/state" 2>/dev/null) ffs=$(getprop sys.usb.ffs.ready) adbd=$(getprop init.svc.adbd)"
exit 0

#!/system/bin/sh
# MTP8350 5.10 GKI: bring up mtp+diag+adb with one USB enumeration.
#
# The system init.usb.rc sets sys.usb.configfs=0 from "on init", while the
# vendor rules set it back to 1 as soon as vendor.usb.controller appears.  If
# the vendor controller is published before the framework has finished its own
# USB configuration, init binds a gadget, the framework changes the
# composition, and init binds it again.  Windows then logs WPD 1006 for each
# disconnect.
#
# Keep persist.vendor.usb.controller.default=none.  That publishes "none" to
# vendor.usb.controller during early boot, so init builds the ffs links but
# never attaches the controller.  After boot_completed, after MTP functionfs is
# owned by the framework, and after the wanted composition has been stable,
# publish the real controller and attach the already-built gadget exactly once.
#
# This script must be idempotent: Magisk has been observed to start service.d
# entries twice.  A stale lock is reclaimed, but two live instances can never
# run the bind sequence concurrently.

LOG=/data/adb/mtp-usb-bind.log
LOCK=/data/adb/mtp-usb-init.lock
G=/config/usb_gadget/g1
C=$G/configs/b.1
WANT=mtp,diag,adb
UDC=a600000.dwc3
STATE=/sys/class/udc/$UDC/state

log() {
    echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "$LOG" 2>/dev/null
}

udc_state() {
    cat "$STATE" 2>/dev/null
}

links_ok() {
    case "$(readlink "$C/f1" 2>/dev/null)" in
        */functions/ffs.mtp) ;;
        *) return 1 ;;
    esac
    case "$(readlink "$C/f2" 2>/dev/null)" in
        */functions/ffs.diag) ;;
        *) return 1 ;;
    esac
    case "$(readlink "$C/f3" 2>/dev/null)" in
        */functions/ffs.adb) ;;
        *) return 1 ;;
    esac
    return 0
}

ffs_mtp_owned() {
    ls -l /proc/[0-9]*/fd/* 2>/dev/null | grep -q '/dev/usb-ffs/mtp/ep0'
}

# Magisk starts service.d scripts in the boot session.  A composition change
# can restart adbd, which kills that session; run the bind transaction in its
# own session so the single attach is not interrupted halfway through.
if [ "${MTP_USB_DETACHED:-0}" != "1" ]; then
    export MTP_USB_DETACHED=1
    setsid sh "$0" >>"$LOG" 2>&1 </dev/null &
    exit 0
fi

if ! mkdir "$LOCK" 2>/dev/null; then
    pid=$(cat "$LOCK/pid" 2>/dev/null)
    alive=0
    if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then
        cmd=$(tr '\0' ' ' < "/proc/$pid/cmdline" 2>/dev/null)
        case "$cmd" in
            *00-mtp-usb-init.sh*) alive=1 ;;
        esac
    fi
    if [ "$alive" = "1" ]; then
        exit 0
    fi
    rm -rf "$LOCK" 2>/dev/null
    mkdir "$LOCK" 2>/dev/null || exit 0
fi
echo $$ > "$LOCK/pid"
trap 'rm -rf "$LOCK"' EXIT

i=0
while [ "$(getprop sys.boot_completed)" != "1" ] && [ "$i" -lt 300 ]; do
    sleep 1
    i=$((i + 1))
done
[ "$(getprop sys.boot_completed)" = "1" ] || exit 0

if [ "$(udc_state)" = "configured" ] &&
   [ "$(getprop sys.usb.state)" = "$WANT" ] &&
   links_ok; then
    log "already configured at start; leaving enumeration untouched"
    exit 0
fi

# Make the framework and vendor selections agree.  This does not touch
# configfs and therefore cannot attach a partially built gadget.
[ "$(getprop persist.vendor.usb.config)" = "$WANT" ] || setprop persist.vendor.usb.config "$WANT"
[ "$(getprop persist.sys.usb.config)" = "$WANT" ] || setprop persist.sys.usb.config "$WANT"
[ "$(getprop sys.usb.config)" = "$WANT" ] || setprop sys.usb.config "$WANT"

i=0
while ! ffs_mtp_owned && [ "$i" -lt 60 ]; do
    sleep 1
    i=$((i + 1))
done
log "mtp ffs owner wait ${i}s owned=$(ffs_mtp_owned && echo 1 || echo 0)"

# Keep the early "none" controller until the framework has stopped changing
# sys.usb.config.  No host-visible attach can happen in this window.
stable=0
i=0
while [ "$i" -lt 45 ] && [ "$stable" -lt 10 ]; do
    if [ "$(getprop sys.usb.config)" = "$WANT" ]; then
        stable=$((stable + 1))
    else
        stable=0
        setprop sys.usb.config "$WANT"
    fi
    sleep 1
    i=$((i + 1))
done
log "settle wait ${i}s stable=${stable}s cfg=$(getprop sys.usb.config) cfgfs=$(getprop sys.usb.configfs) ctl=$(getprop sys.usb.controller) udc=$(udc_state) ffs=$(getprop sys.usb.ffs.ready)"

# The vendor rule uses sys.usb.controller when init builds the composition.
# Because configfs is already 1 and the composition was built with "none",
# this property change does not re-enumerate by itself.
setprop vendor.usb.controller "$UDC"
setprop sys.usb.controller "$UDC"

if [ "$(getprop sys.usb.configfs)" != "1" ]; then
    setprop sys.usb.configfs 1
fi

i=0
while ! links_ok && [ "$i" -lt 20 ]; do
    sleep 1
    i=$((i + 1))
done
log "links wait ${i}s ok=$(links_ok && echo 1 || echo 0) f1=$(readlink "$C/f1" 2>/dev/null) f2=$(readlink "$C/f2" 2>/dev/null) f3=$(readlink "$C/f3" 2>/dev/null)"

if [ -z "$(cat "$G/UDC" 2>/dev/null)" ] && links_ok; then
    echo "$UDC" > "$G/UDC" 2>/dev/null
    log "direct attach rc=$? udc=$(udc_state)"
fi

i=0
while [ "$i" -lt 30 ]; do
    if [ "$(getprop sys.usb.state)" = "$WANT" ] && [ "$(udc_state)" = "configured" ]; then
        break
    fi
    sleep 1
    i=$((i + 1))
    [ $((i % 5)) -eq 0 ] && log "bind wait ${i}s udc=$(udc_state) usb=$(getprop sys.usb.state) adbd=$(getprop init.svc.adbd) ffs=$(getprop sys.usb.ffs.ready)"
done
log "after attach: udc=$(udc_state) usb=$(getprop sys.usb.state) adbd=$(getprop init.svc.adbd) ffs=$(getprop sys.usb.ffs.ready) links=$(links_ok && echo ok || echo bad)"

if [ "$(getprop sys.usb.state)" != "$WANT" ] || [ "$(udc_state)" != "configured" ]; then
    # Failure recovery only.  Normal boots never execute this branch.
    log "single attach did not complete; one controlled rearm"
    echo "" > "$G/UDC" 2>/dev/null
    setprop sys.usb.configfs 0
    sleep 1
    setprop sys.usb.config "$WANT"
    sleep 1
    setprop sys.usb.configfs 1
    i=0
    while [ "$i" -lt 30 ]; do
        if [ "$(getprop sys.usb.state)" = "$WANT" ] && [ "$(udc_state)" = "configured" ]; then
            break
        fi
        sleep 1
        i=$((i + 1))
    done
    log "after rearm: udc=$(udc_state) usb=$(getprop sys.usb.state) adbd=$(getprop init.svc.adbd) ffs=$(getprop sys.usb.ffs.ready)"
fi

# Publish the result outside /data/adb (0700) so a non-root adb shell can
# verify a cold boot without restarting adbd and perturbing USB enumeration.
cp "$LOG" /data/local/tmp/mtp-usb-bind.log 2>/dev/null
chmod 644 /data/local/tmp/mtp-usb-bind.log 2>/dev/null
{
    echo "date=$(date '+%Y-%m-%d %H:%M:%S')"
    echo "boot_completed=$(getprop sys.boot_completed)"
    echo "usb_config=$(getprop sys.usb.config)"
    echo "usb_state=$(getprop sys.usb.state)"
    echo "usb_configfs=$(getprop sys.usb.configfs)"
    echo "vendor_usb_controller=$(getprop vendor.usb.controller)"
    echo "sys_usb_controller=$(getprop sys.usb.controller)"
    echo "persist_vendor_controller_default=$(getprop persist.vendor.usb.controller.default)"
    echo "adbd=$(getprop init.svc.adbd)"
    echo "ffs_ready=$(getprop sys.usb.ffs.ready)"
    echo "udc_state=$(udc_state)"
    echo "links_ok=$(links_ok && echo 1 || echo 0)"
} > /data/local/tmp/mtp-usb-status.txt 2>/dev/null
chmod 644 /data/local/tmp/mtp-usb-status.txt 2>/dev/null

# Restore a non-default dual-port selection after the initial single attach.
# The common case (USB0 device / USB1 host / MTP) is already active and does
# not touch the gadget a second time.
if [ -f /data/adb/mtp8350_usb_dual.conf ] &&
   [ -x /data/adb/mtp-usb-dual.sh ]; then
    . /data/adb/mtp8350_usb_dual.conf
    if [ "$USB0_ROLE" != "device" ] || [ "$USB1_ROLE" != "host" ] ||
       [ "$USB_FUNC" != "mtp" ]; then
        log "restoring saved usb0=$USB0_ROLE usb1=$USB1_ROLE func=$USB_FUNC"
        setsid /data/adb/mtp-usb-dual.sh load >>"$LOG" 2>&1 </dev/null &
    fi
fi

exit 0

#!/system/bin/sh
# Persist the wall clock across power cycles on boards whose PMIC RTC is not
# writable by the AP.  The epoch file lives on /data because the Magisk
# service.d namespace cannot see /mnt/vendor/persist at early boot.
#
# A stale PID lock previously blocked the restore path after reboot: the
# recorded PID was reused by an unrelated daemon, so the script exited before
# calling date(1).  Validate the lock owner by boot id and command line
# instead of trusting a recycled PID.

F=/data/adb/mtp_time/epoch
B=$F.bak
D=${F%/*}
LOCK=$D/lock
LOG=/data/local/tmp/mtp-time.log
MIN=1704067200
MAX=4102444800
INTERVAL=30

mkdir -p "$D" 2>/dev/null
chmod 700 "$D" 2>/dev/null

BOOT=$(cat /proc/sys/kernel/random/boot_id 2>/dev/null)
if ! mkdir "$LOCK" 2>/dev/null; then
    old_boot=$(cat "$LOCK/boot" 2>/dev/null)
    old_pid=$(cat "$LOCK/pid" 2>/dev/null)
    if [ "$old_boot" = "$BOOT" ] && [ -n "$old_pid" ] &&
       [ -r "/proc/$old_pid/cmdline" ] &&
       tr '\0' ' ' < "/proc/$old_pid/cmdline" | grep -q '99-mtp-time.sh'; then
        exit 0
    fi
    rm -rf "$LOCK" 2>/dev/null
    mkdir "$LOCK" 2>/dev/null || exit 0
fi
printf '%s\n' "$BOOT" > "$LOCK/boot" 2>/dev/null
printf '%s\n' "$$" > "$LOCK/pid" 2>/dev/null
trap 'rm -rf "$LOCK" 2>/dev/null' EXIT HUP INT TERM

log() {
    echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "$LOG" 2>/dev/null
}

valid() {
    case "$1" in
        ''|*[!0-9]*) return 1 ;;
    esac
    [ "${#1}" -eq 10 ] || return 1
    [ "$1" -ge "$MIN" ] && [ "$1" -le "$MAX" ]
}

read_epoch() {
    [ -f "$1" ] || return 1
    v=$(cat "$1" 2>/dev/null)
    valid "$v" || return 1
    printf '%s' "$v"
}

apply() {
    v=$1
    date "@$v" >/dev/null 2>&1 || return 1
    now=$(date +%s)
    [ "$now" -ge "$((v - 5))" ] && [ "$now" -le "$((v + 5))" ]
}

restore() {
    # post-fs-data.d has already restored the epoch plus the elapsed boot
    # time.  Only fall back to the raw epoch when the clock is still older
    # than the saved value, so the late service start does not move it back.
    now=$(date +%s)
    if v=$(read_epoch "$F"); then
        if [ "$now" -lt "$((v - 5))" ] && apply "$v"; then
            log "restored $v from primary"
            return 0
        fi
    fi
    if v=$(read_epoch "$B"); then
        if [ "$now" -lt "$((v - 5))" ] && apply "$v"; then
            log "restored $v from backup"
            return 0
        fi
    fi
    return 0
}

save() {
    v=$1
    printf '%s\n' "$v" > "$F.tmp" 2>/dev/null || return 1
    sync
    [ "$(cat "$F.tmp" 2>/dev/null)" = "$v" ] || return 1
    if valid "$(cat "$F" 2>/dev/null)"; then
        cp -f "$F" "$B" 2>/dev/null
    fi
    mv -f "$F.tmp" "$F" 2>/dev/null || return 1
    chmod 600 "$F" 2>/dev/null
    sync
}

log "start pid $$"
restore

while true; do
    now=$(date +%s)
    saved=$(read_epoch "$F") || saved=0
    if [ "$saved" -ge "$MIN" ] && [ "$now" -lt "$((saved - 60))" ]; then
        if apply "$saved"; then
            log "clock moved back to saved epoch $saved"
            now=$saved
        fi
    fi
    if [ "$now" -ge "$MIN" ] && [ "$now" -le "$MAX" ] && [ "$now" -ge "$saved" ]; then
        if [ "$saved" -eq 0 ] || [ "$((now - saved))" -ge "$INTERVAL" ]; then
            if save "$now"; then
                log "saved $now"
            fi
        fi
    fi
    sleep 30
done

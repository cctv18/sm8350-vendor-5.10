#!/system/bin/sh
# Early wall-clock restore for boards without a battery-backed AP RTC.
# Runs from Magisk post-fs-data.d, before the late_start service that keeps
# saving the epoch.  Adds the elapsed boot time so a late restore does not
# move the clock backwards.

F=/data/adb/mtp_time/epoch
B=$F.bak
LOG=/data/local/tmp/mtp-time-early.log
MIN=1704067200

valid() {
    case "$1" in
        ''|*[!0-9]*) return 1 ;;
    esac
    [ "${#1}" -eq 10 ] || return 1
    [ "$1" -ge "$MIN" ]
}

read_epoch() {
    [ -f "$1" ] || return 1
    v=$(cat "$1" 2>/dev/null)
    valid "$v" || return 1
    printf '%s' "$v"
}

v=$(read_epoch "$F" 2>/dev/null)
if [ -z "$v" ]; then
    v=$(read_epoch "$B" 2>/dev/null)
fi
[ -n "$v" ] || exit 0

up=$(cut -d. -f1 /proc/uptime 2>/dev/null)
case "$up" in
    ''|*[!0-9]*) up=0 ;;
esac
[ "$up" -ge 0 ] && [ "$up" -le 600 ] || up=0

target=$((v + up))
if date "@$target" >/dev/null 2>&1; then
    echo "$(date '+%Y-%m-%d %H:%M:%S') restored $v + uptime ${up}s -> $target" >> "$LOG" 2>/dev/null
fi
exit 0

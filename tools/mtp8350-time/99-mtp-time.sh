#!/system/bin/sh
# Persist the wall clock on boards whose PMIC RTC is not writable by the AP.
# The epoch file lives on /data because /mnt/vendor/persist is outside the
# Magisk mount namespace when service.d scripts start.
F=/data/adb/mtp_time/epoch
D=${F%/*}
MIN=1704067200

mkdir -p "$D" 2>/dev/null
chmod 700 "$D" 2>/dev/null

restore() {
    [ -f "$F" ] || return 0
    e=$(cat "$F" 2>/dev/null)
    case "$e" in
        ''|*[!0-9]*) return 0 ;;
    esac
    [ "$e" -ge "$MIN" ] || return 0
    date "@$e" >/dev/null 2>&1
}

restore
while true; do
    now=$(date +%s)
    saved=0
    if [ -f "$F" ]; then
        saved=$(cat "$F" 2>/dev/null)
        case "$saved" in
            ''|*[!0-9]*) saved=0 ;;
        esac
        if [ "$saved" -ge "$MIN" ] && [ "$now" -lt "$((saved - 60))" ]; then
            date "@$saved" >/dev/null 2>&1
            now=$saved
        fi
    fi
    if [ "$now" -ge "$MIN" ] && [ "$now" -ge "$saved" ]; then
        echo "$now" > "$F.tmp" && mv "$F.tmp" "$F" && chmod 600 "$F"
    fi
    sleep 30
done
#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
set -eu

sys=${1:-/sys}
zones=${2:-/sys/firmware/devicetree/base/soc/thermal-zones}

[ -d "$sys/class/thermal" ] || {
    echo "Thermal sysfs directory is missing" >&2
    exit 1
}
[ -d "$zones" ] || {
    echo "Thermal device-tree directory is missing" >&2
    exit 1
}
matched=0

for zone in "$sys"/class/thermal/thermal_zone*; do
    [ -f "$zone/type" ] || continue
    type=$(cat "$zone/type")
    property=$zones/$type/thermal-governor
    [ -f "$property" ] || continue
    matched=$((matched + 1))
    policy=$(tr -d '\000' < "$property")
    case "$policy" in
        user_space|step_wise|fair_share|bang_bang|power_allocator) ;;
        *) echo "Unsupported thermal policy for $type: $policy" >&2; exit 1 ;;
    esac
    current=$(cat "$zone/policy")
    if [ "$current" != "$policy" ]; then
        printf '%s\n' "$policy" > "$zone/policy"
    fi
    current=$(cat "$zone/policy")
    if [ "$current" != "$policy" ]; then
        echo "Thermal policy did not apply for $type: $current" >&2
        exit 1
    fi
    printf '%s %s\n' "$type" "$current"
done

[ "$matched" -gt 0 ] || {
    echo "No registered thermal zones match a device-tree policy" >&2
    exit 1
}

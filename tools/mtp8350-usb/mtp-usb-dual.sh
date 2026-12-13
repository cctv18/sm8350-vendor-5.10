#!/system/bin/sh
# MTP8350 dual-USB role and composition manager.
#
# Port 0 is the debug Type-C connector backed by the PMIC-GLINK UCSI
# transport.  Port 1 is the OTG Type-C connector backed by the dwc3
# usb-role-switch.  Both role files are the kernel's native interfaces:
# the tool never invents a role the controller did not accept.
#
# Function changes are written straight to sys.usb.config.  The vendor
# init.qcom.usb.rc rules own the configfs links and the UDC attach, so a
# single property write produces exactly one enumeration.  Going through
# "none" first makes the framework re-apply its own composition while the
# gadget is down, which is what made earlier PTP/MIDI/MTP switches bounce
# back to MTP.  The framework's USB service does not watch sys.usb.config,
# so a direct write stays in effect.

CONF_DIR=/data/vendor/mtp8350
CONF=$CONF_DIR/usb_dual.conf
LOG=$CONF_DIR/usb_dual.log
TETHER_LOG=$CONF_DIR/tether.log
DNSMASQ_PID=$CONF_DIR/dnsmasq-usb0.pid
R0=/sys/class/usb_role/a600000.dwc3-role-switch/role
R0T=/sys/class/typec/port0/data_role
R1=/sys/class/usb_role/a800000.dwc3-role-switch/role
G=/config/usb_gadget/g1

mkdir -p "$CONF_DIR" 2>/dev/null

log() {
    echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "$LOG" 2>/dev/null
}

cur0() {
    cat "$R0" 2>/dev/null
}

cur1() {
    cat "$R1" 2>/dev/null
}

tether_active() {
    pid=$(cat "$DNSMASQ_PID" 2>/dev/null)
    [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null &&
        [ "$(cat /sys/class/net/usb0/carrier 2>/dev/null)" = "1" ] &&
        ip -4 addr show usb0 2>/dev/null | grep -q 'inet '
}

status() {
    udc=$(cat "$G/UDC" 2>/dev/null)
    r0=$(cur0)
    r1=$(cur1)
    # a600000 has no usb-role-switch node: its gadget binding is the only
    # truthful indication that the debug port is in device mode.
    if [ -z "$r0" ]; then
        [ "$udc" = "a600000.dwc3" ] && r0=device || r0=host
    fi
    if [ -z "$r1" ]; then
        [ "$udc" = "a800000.dwc3" ] && r1=device || r1=host
    fi
    case "$udc" in
        a600000.dwc3) devport=usb0 ;;
        a800000.dwc3) devport=usb1 ;;
        *)            devport=none ;;
    esac
    echo "usb0_role=$r0"
    echo "usb0_raw=$(cat "$R0T" 2>/dev/null)"
    echo "usb1_role=$r1"
    echo "device_port=$devport"
    echo "usb_config=$(getprop sys.usb.config)"
    echo "usb_state=$(getprop sys.usb.state)"
    echo "udc=$(cat "$G/UDC" 2>/dev/null)"
    if tether_active; then
        echo "tether=on"
    else
        echo "tether=off"
    fi
    # lsusb is not installed on the GKI ramdisk; derive host devices from
    # sysfs and report only real USB volumes (SCSI block major 8) as U-disks.
    n=0
    for d in /sys/bus/usb/devices/*; do
        case "$(basename "$d")" in
            usb*|[0-9]*-0:*) ;;
            [0-9]-*) n=$((n + 1)) ;;
        esac
    done
    echo "usb_host_devices=$n"
    udisk=
    for v in /storage/*; do
        b=$(basename "$v")
        [ "$b" = emulated ] && continue
        [ "$b" = self ] && continue
        # /storage is a FUSE view; resolve the real block device from the
        # matching /mnt/media_rw mount instead.
        src=$(mount 2>/dev/null | sed -n "s|^\(/dev/block/[^ ]*\) on /mnt/media_rw/$b .*|\1|p" | head -n 1)
        case "$src" in
            /dev/block/vold/public:8,*) udisk="$udisk $b" ;;
        esac
    done
    echo "udisk=$udisk"
}

set0() {
    if [ ! -e "$R0" ]; then
        # The debug controller registers as a fixed peripheral.  Report the
        # role it can actually provide instead of pretending a switch exists.
        [ "$1" = "device" ]
        return
    fi
    [ "$(cur0)" = "$1" ] && return 0
    echo "$1" > "$R0" 2>/dev/null || return 1
    i=0
    while [ "$i" -lt 4 ]; do
        sleep 1
        [ "$(cur0)" = "$1" ] && return 0
        i=$((i + 1))
    done
    return 1
}

set1() {
    [ "$(cur1)" = "$1" ] && return 0
    echo "$1" > "$R1" 2>/dev/null || return 1
    sleep 1
    [ "$(cur1)" = "$1" ] || return 1
}

# Accept the states init actually publishes.  The diag function is optional
# in the state string, and the HAL omits adb when it is already enabled.
state_ok() {
    st=$(getprop sys.usb.state)
    case "$1" in
        mtp)   [ "$st" = "mtp,diag,adb" ] || [ "$st" = "mtp,adb" ] ;;
        ptp)   [ "$st" = "ptp,adb" ] || [ "$st" = "ptp" ] ;;
        midi)  [ "$st" = "midi,adb" ] || [ "$st" = "midi" ] ;;
        rndis) [ "$st" = "rndis,diag,adb" ] || [ "$st" = "rndis,adb" ] ;;
        none)  [ "$st" = "diag,adb" ] || [ "$st" = "adb" ] || [ -z "$st" ] ;;
        *)     [ "$st" = "$1" ] ;;
    esac
}

wait_state() {
    want=$1
    i=0
    # adbd republishes sys.usb.ffs.ready only after it has reopened the
    # functionfs endpoints, so a composition that includes ADB can take a
    # while to appear after a HAL-owned switch.
    while [ "$i" -lt 30 ]; do
        state_ok "$want" && return 0
        sleep 1
        i=$((i + 1))
    done
    return 1
}

ensure_rndis() {
    # CONFIG_USB_F_RNDIS may be built into the kernel (android12-5.10) or
    # supplied as a module (android13-5.10).  A built-in function has no
    # /proc/modules line, so use the configfs instance and kallsyms as the
    # authoritative signals before trying to load anything.
    if [ ! -d "$G/functions/rndis.rndis" ] &&
       ! grep -q usb_f_rndis /proc/kallsyms 2>/dev/null; then
        ko=""
        for c in /data/adb/modules/mtp8350_usb_dual/usb_f_rndis.ko \
                 /data/adb/modules/mtp8350_usb_rndis/usb_f_rndis.ko \
                 /data/adb/usb_f_rndis.ko /data/local/tmp/usb_f_rndis_ef.ko \
                 /data/local/tmp/usb_f_rndis.ko; do
            [ -f "$c" ] && ko=$c && break
        done
        [ -n "$ko" ] && insmod "$ko" 2>>"$LOG"
    fi
    [ -d "$G/functions/rndis.rndis" ] ||
        grep -q usb_f_rndis /proc/kallsyms 2>/dev/null || return 1

    [ "$(getprop vendor.usb.rndis.func.name)" = "rndis" ] ||
        setprop vendor.usb.rndis.func.name rndis
    if [ ! -d "$G/functions/rndis.rndis" ]; then
        mkdir -p "$G/functions/rndis.rndis" 2>>"$LOG" || return 1
    fi
    d=$G/functions/rndis.rndis/os_desc/interface.rndis
    if [ -d "$d" ]; then
        echo 1 > "$G/os_desc/use" 2>/dev/null
        printf 'RNDIS' > "$d/compatible_id" 2>/dev/null
        printf '5162001' > "$d/sub_compatible_id" 2>/dev/null
    fi
    return 0
}

tether_on() {
    {
        echo "=== $(date '+%F %T') tether_on"
        i=0
        while [ ! -e /sys/class/net/usb0 ] && [ "$i" -lt 20 ]; do
            sleep 1
            i=$((i + 1))
        done
        [ -e /sys/class/net/usb0 ] || { echo "usb0 missing"; exit 3; }
        # Wait for the host to finish configuring the RNDIS data channel.
        i=0
        while [ "$(cat /sys/class/net/usb0/carrier 2>/dev/null)" != "1" ] &&
              [ "$i" -lt 20 ]; do
            sleep 1
            i=$((i + 1))
        done
        ip link set usb0 up
        ip addr flush dev usb0
        ip addr add 192.168.220.38/24 dev usb0
        echo 1 > /proc/sys/net/ipv4/ip_forward
        up=$(ip route get 223.5.5.5 2>/dev/null |
             sed -n 's/.* dev \([^ ]*\).*/\1/p' | head -1)
        [ -z "$up" ] && up=wlan0
        echo "upstream=$up"
        # Locally generated replies to the tethered host (ICMP echo reply,
        # TCP SYN-ACK) have no fwmark and would otherwise follow the
        # "iif lo lookup wlan0" policy rule and leave through wlan0.  Put
        # the tethered subnet and our own address back on the main table
        # before that rule.
        ip rule del to 192.168.220.0/24 lookup main 2>/dev/null
        ip rule add to 192.168.220.0/24 lookup main priority 9000
        ip rule del from 192.168.220.38 lookup main 2>/dev/null
        ip rule add from 192.168.220.38 lookup main priority 9001
        # Forwarded packets have no fwmark, so the main table has no default.
        # Reuse the upstream network's table for traffic entering from usb0.
        ip rule del iif usb0 lookup "$up" 2>/dev/null
        ip rule add iif usb0 lookup "$up" priority 18000
        iptables -t nat -C tetherctrl_nat_POSTROUTING -o "$up" \
            -j MASQUERADE 2>/dev/null ||
            iptables -t nat -A tetherctrl_nat_POSTROUTING -o "$up" \
                -j MASQUERADE
        # tetherctrl_FORWARD ends with a DROP rule: insert in front of it.
        iptables -C tetherctrl_FORWARD -i usb0 -o "$up" -j ACCEPT 2>/dev/null ||
            iptables -I tetherctrl_FORWARD 1 -i usb0 -o "$up" -j ACCEPT
        iptables -C tetherctrl_FORWARD -i "$up" -o usb0 -m conntrack \
            --ctstate RELATED,ESTABLISHED -j ACCEPT 2>/dev/null ||
            iptables -I tetherctrl_FORWARD 1 -i "$up" -o usb0 -m conntrack \
                --ctstate RELATED,ESTABLISHED -j ACCEPT
        kill "$(cat "$DNSMASQ_PID" 2>/dev/null)" 2>/dev/null
        pkill -f 'dnsmasq.*usb0' 2>/dev/null
        sleep 1
        # DNS is disabled (port 0): the vendor image already runs a dnsmasq
        # for Wi-Fi tethering on port 53, and only DHCP is needed here.
        /system/bin/dnsmasq --interface=usb0 --bind-interfaces --port=0 \
            --dhcp-range=192.168.220.100,192.168.220.200,255.255.255.0,12h \
            --dhcp-option=3,192.168.220.38 \
            --dhcp-option=6,223.5.5.5,119.29.29.29 \
            --pid-file="$DNSMASQ_PID" --leasefile-ro \
            --no-resolv --server=223.5.5.5 --server=119.29.29.29 \
            --user=root --group=root </dev/null
        echo "dnsmasq rc=$?"
        # The host may have run DHCP before dnsmasq was listening.  A short
        # media bounce makes it retry without rebuilding the gadget.
        ip link set usb0 down
        sleep 1
        ip link set usb0 up
        ip -4 addr show usb0 | head -3
    } >> "$TETHER_LOG" 2>&1 </dev/null
    tether_active
}

tether_off() {
    kill "$(cat "$DNSMASQ_PID" 2>/dev/null)" 2>/dev/null
    pkill -f 'dnsmasq.*usb0' 2>/dev/null
    rm -f "$DNSMASQ_PID" 2>/dev/null
    ip rule del iif usb0 2>/dev/null
    ip rule del to 192.168.220.0/24 lookup main 2>/dev/null
    ip rule del from 192.168.220.38 lookup main 2>/dev/null
    iptables -t nat -D tetherctrl_nat_POSTROUTING -o wlan0 -j MASQUERADE 2>/dev/null
    iptables -D tetherctrl_FORWARD -i usb0 -o wlan0 -j ACCEPT 2>/dev/null
    iptables -D tetherctrl_FORWARD -i wlan0 -o usb0 -m conntrack \
        --ctstate RELATED,ESTABLISHED -j ACCEPT 2>/dev/null
    ip addr flush dev usb0 2>/dev/null
    log "tether_off"
}

fw_func() {
    dumpsys usb 2>/dev/null |
        sed -n 's/.*current_functions=\([A-Z]*\).*/\1/p' | head -n 1
}

apply_comp() {
    case "$key" in
        mtp)
            if [ "$(fw_func)" != "MTP" ]; then
                svc usb setFunctions mtp
                i=0
                while [ "$i" -lt 10 ]; do
                    case "$(getprop sys.usb.state)" in
                        mtp|mtp,adb|mtp,diag,adb) break ;;
                    esac
                    sleep 1
                    i=$((i + 1))
                done
            fi
            setprop sys.usb.config "$comp"
            ;;
        ptp|midi)
            svc usb setFunctions "$key"
            ;;
        *)
            setprop sys.usb.config "$comp"
            ;;
    esac
}

setfunc() {
    case "$1" in
        mtp)    comp=mtp,diag,adb;  key=mtp ;;
        ptp)    comp=ptp,adb;       key=ptp ;;
        midi)   comp=midi,adb;      key=midi ;;
        tether) comp=rndis,diag,adb; key=rndis ;;
        none)   comp=diag,adb;      key=none ;;
        *) return 2 ;;
    esac

    if [ "$key" = "rndis" ] && ! ensure_rndis; then
        echo "rndis function unavailable"
        return 6
    fi

    if [ "$(getprop sys.usb.config)" = "$comp" ] && state_ok "$key"; then
        if [ "$key" = "rndis" ]; then
            tether_on
        else
            tether_off
        fi
        return 0
    fi

    # The framework owns the MtpService lifecycle: it starts the responder
    # only when its own current function is MTP.  A direct sys.usb.config
    # write is invisible to it, so apply_comp brings the framework state to
    # MTP first and then adds the diag function that the HAL bitmask cannot
    # express.  PTP and MIDI also go through the HAL for the same reason.
    apply_comp

    if ! wait_state "$key"; then
        # One controlled retry: some controllers reject the first attach
        # while the role switch is still settling.
        apply_comp
        wait_state "$key" || return 5
    fi

    if [ "$key" = "rndis" ]; then
        tether_on || return 7
    else
        tether_off
    fi
    return 0
}

setudc() {
    want=$1
    [ "$(cat "/sys/class/udc/$want/state" 2>/dev/null)" = "configured" ] &&
        return 0
    cur=$(cat "$G/UDC" 2>/dev/null)
    [ "$cur" = "$want" ] && return 0

    # Unbind only when another controller currently owns the gadget.  Writing
    # a second UDC name while bound is rejected with EBUSY, and a parallel
    # init attach can win the race, so re-read the state after every attempt.
    if [ -n "$cur" ]; then
        echo "" > "$G/UDC" 2>/dev/null
        i=0
        while [ -n "$(cat "$G/UDC" 2>/dev/null)" ] && [ "$i" -lt 10 ]; do
            sleep 1
            i=$((i + 1))
        done
    fi

    i=0
    while [ "$i" -lt 10 ]; do
        echo "$want" > "$G/UDC" 2>/dev/null
        sleep 1
        [ "$(cat "$G/UDC" 2>/dev/null)" = "$want" ] && return 0
        i=$((i + 1))
    done
    # Accept a target that is bound but was not visible during a transient
    # read; the caller reports "pending" instead of failing the whole apply.
    [ "$(cat "$G/UDC" 2>/dev/null)" = "$want" ]
}

case "$1" in
    status)
        status
        ;;
    apply)
        u0=$2
        u1=$3
        fn=$4
        rc=0
        case "$u0" in device|host) ;; *) echo "bad usb0 role: $u0"; exit 2 ;; esac
        case "$u1" in device|host) ;; *) echo "bad usb1 role: $u1"; exit 2 ;; esac
        if [ "$u0" = device ] && [ "$u1" = device ]; then
            echo "only one port may be device (usb0 and usb1 are both device)"
            exit 2
        fi

        # A function change restarts adbd, which tears down the adb shell
        # that launched this script.  Run the real transaction in a new
        # session so the UDC attach and tether setup survive that restart.
        if [ "${MTP_USB_APPLY_DETACHED:-0}" != "1" ]; then
            export MTP_USB_APPLY_DETACHED=1
            setsid sh "$0" apply "$u0" "$u1" "$fn" >>"$LOG" 2>&1 </dev/null &
            echo "detached pid=$!"
            exit 0
        fi

        # Serialize applies: a composition change takes several seconds and
        # two overlapping requests would rebuild the gadget twice.
        LOCKDIR=$CONF_DIR/apply.lock
        if ! mkdir "$LOCKDIR" 2>/dev/null; then
            pid=$(cat "$LOCKDIR/pid" 2>/dev/null)
            age=0
            if [ -d "$LOCKDIR" ]; then
                now=$(date +%s)
                then=$(stat -c %Y "$LOCKDIR" 2>/dev/null)
                [ -n "$then" ] && age=$((now - then))
            fi
            if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null &&
               [ "$age" -lt 90 ]; then
                echo "busy: another apply is running"
                exit 8
            fi
            rm -rf "$LOCKDIR" 2>/dev/null
            mkdir "$LOCKDIR" 2>/dev/null || exit 8
        fi
        echo $$ > "$LOCKDIR/pid"
        trap 'rm -rf "$LOCKDIR"' EXIT

        if [ "$u0" = device ]; then
            devudc=a600000.dwc3
        elif [ "$u1" = device ]; then
            devudc=a800000.dwc3
        else
            devudc=
        fi

        # A UDC can only belong to one gadget.  Release the old port before
        # changing roles so init cannot attach the wrong controller mid-apply.
        curudc=$(cat "$G/UDC" 2>/dev/null)
        if [ -n "$curudc" ] && [ "$curudc" != "$devudc" ]; then
            echo "" > "$G/UDC" 2>/dev/null
            i=0
            while [ -n "$(cat "$G/UDC" 2>/dev/null)" ] && [ "$i" -lt 10 ]; do
                sleep 1
                i=$((i + 1))
            done
        fi

        # Port 1 first: its role switch is local and reversible.
        if set1 "$u1"; then
            echo "usb1=$u1 ok"
        else
            echo "usb1=$u1 failed"
            rc=3
        fi

        # Port 0 depends on the PMIC-GLINK PPM and on the attached
        # partner.  The write can be accepted while the PPM refuses the
        # data-role swap; verify the current role instead of the errno.
        if set0 "$u0"; then
            echo "usb0=$u0 ok"
        else
            echo "usb0=$u0 rejected (PPM or attached partner)"
            rc=4
        fi

        if [ -n "$devudc" ]; then
            # Keep init's composition engine aimed at the port that is
            # actually in device mode before asking for a composition.
            [ "$(getprop vendor.usb.controller)" = "$devudc" ] ||
                setprop vendor.usb.controller "$devudc"
            [ "$(getprop sys.usb.controller)" = "$devudc" ] ||
                setprop sys.usb.controller "$devudc"
            if setfunc "$fn"; then
                echo "func=$fn ok"
            else
                echo "func=$fn failed"
                rc=5
            fi
            if setudc "$devudc"; then
                echo "udc=$devudc ok"
            else
                echo "udc=$devudc pending"
            fi
        else
            setprop vendor.usb.controller none
            setprop sys.usb.controller none
            setprop sys.usb.config none
            tether_off
            echo "func=none (no device port)"
        fi

        log "apply usb0=$u0 usb1=$u1 func=$fn rc=$rc"
        status
        exit "$rc"
        ;;
    save)
        mkdir -p "$CONF_DIR" 2>/dev/null
        {
            echo "USB0_ROLE=$2"
            echo "USB1_ROLE=$3"
            echo "USB_FUNC=$4"
        } > "$CONF"
        log "save usb0=$2 usb1=$3 func=$4"
        echo "saved $CONF"
        ;;
    load)
        [ -f "$CONF" ] || exit 1
        . "$CONF"
        export MTP_USB_APPLY_DETACHED=1
        exec "$0" apply "$USB0_ROLE" "$USB1_ROLE" "$USB_FUNC"
        ;;
    tether)
        case "$2" in
            on)  ensure_rndis && setfunc tether ;;
            off) tether_off ;;
            *)   echo "usage: $0 tether on|off"; exit 2 ;;
        esac
        ;;
    *)
        echo "usage: $0 status|apply <usb0> <usb1> <func>|save <usb0> <usb1> <func>|load|tether on|off"
        exit 1
        ;;
esac

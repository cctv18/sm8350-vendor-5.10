#!/system/bin/sh
# Publish configfs names before init's on-boot USB rules run, then load the
# RNDIS function whose IAD uses Class EF/SubClass 04/Protocol 01.  Windows
# rndiscmp.inf only binds that combination (or MS_SUBCOMP_5162001).
MODDIR=${0%/*}
LOG=/data/adb/mtp-usb-boot.log
log() { echo "$(date '+%F %T') $*" >> "$LOG" 2>/dev/null; }

setprop vendor.usb.use_ffs_mtp 1
setprop vendor.usb.rndis.func.name rndis

if [ ! -d /sys/module/usb_f_rndis ] &&
   [ -f "$MODDIR/usb_f_rndis.ko" ]; then
    insmod "$MODDIR/usb_f_rndis.ko" 2>>"$LOG"
    log "insmod usb_f_rndis rc=$?"
fi

cp "$MODDIR/mtp-usb-dual.sh" /data/adb/mtp-usb-dual.sh
chmod 755 /data/adb/mtp-usb-dual.sh
cp "$MODDIR/00-mtp-usb-init.sh" /data/adb/service.d/00-mtp-usb-init.sh
chmod 755 /data/adb/service.d/00-mtp-usb-init.sh
log "props ffs=$(getprop vendor.usb.use_ffs_mtp) rndis=$(getprop vendor.usb.rndis.func.name) loaded=$(grep -c '^usb_f_rndis ' /proc/modules)"

#!/system/bin/sh
# Android's BOOT_COMPLETED receiver normally starts the status service.  This
# is a fallback for the case where the app is still in the stopped state.
i=0
while [ "$(getprop sys.boot_completed)" != "1" ] && [ "$i" -lt 300 ]; do
    sleep 1
    i=$((i + 1))
done
setprop vendor.usb.use_ffs_mtp 1
setprop vendor.usb.rndis.func.name rndis
i=0
while [ "$i" -lt 30 ]; do
    pm path com.mtp8350.usbdual >/dev/null 2>&1 && break
    sleep 2
    i=$((i + 1))
done
am start-foreground-service -n com.mtp8350.usbdual/.UsbDualService >>/data/adb/mtp-usb-boot.log 2>&1
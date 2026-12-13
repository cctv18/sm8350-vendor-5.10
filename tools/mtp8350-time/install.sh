#!/system/bin/sh
# Install the wall-clock fallback on a Magisk-rooted device.
set -e
here=$(cd "$(dirname "$0")" && pwd)
adb push "$here/99-mtp-time-restore.sh" /data/adb/post-fs-data.d/99-mtp-time-restore.sh
adb push "$here/99-mtp-time.sh" /data/adb/service.d/99-mtp-time.sh
adb shell chmod 0755 /data/adb/post-fs-data.d/99-mtp-time-restore.sh
adb shell chmod 0755 /data/adb/service.d/99-mtp-time.sh
adb shell ls -l /data/adb/post-fs-data.d/99-mtp-time-restore.sh
adb shell ls -l /data/adb/service.d/99-mtp-time.sh

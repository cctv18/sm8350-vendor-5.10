MTP8350 wall-clock persistence
==============================

The PMK8350 RTC is present and rtc-pm8xxx binds /dev/rtc0, but the RTC
registers are owned by another SPMI execution environment.  APPS writes
are rejected, and forcing them through the arbiter resets the PMIC.  On
this board /sys/class/rtc/rtc0/date reads 1970-01-01, so the AP has no
usable battery-backed clock at all.

The fallback keeps an epoch file on /data:

  * 99-mtp-time-restore.sh runs from post-fs-data.d, adds the elapsed
    boot time, and restores the clock before the late_start services;
  * 99-mtp-time.sh runs from service.d, keeps a backup, re-applies the
    saved value if the clock jumps backwards, and saves every 30 s;
  * values below 2024-01-01 are ignored so the build-time fallback is
    never persisted.

A full power cycle cannot know how long the board was unpowered.  The
restored time is therefore the last saved epoch plus the elapsed boot
time; with a 30 s save interval and a short power cut the residual error
is normally under one minute.  Network time correction (NITZ/NTP), when
available, supersedes the restored value.

Install on a Magisk-rooted device:

    sh install.sh

The early restore must run from post-fs-data.d, not service.d: the late
service starts tens of seconds into boot, and restoring there moves the
clock backwards after the early value has already advanced.

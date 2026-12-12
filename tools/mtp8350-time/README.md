MTP8350 wall-clock persistence
==============================

The PMK8350 RTC is present and rtc-pm8xxx binds /dev/rtc0, but the RTC
registers are owned by another SPMI execution environment.  APPS writes
are rejected, and forcing them through the arbiter resets the PMIC.  The
Qualcomm time daemon keeps ats_* files under /mnt/vendor/persist/time and
restores them on warm reboot, but a full power loss can still fall back to
the build date.

99-mtp-time.sh closes that gap with an epoch file on /data:

  * at service start it restores the saved epoch if the current clock is
    older than the saved value;
  * while the system runs it writes the current epoch every 30 seconds;
  * values below 2024-01-01 are ignored so the build-time fallback is
    never persisted.

Install on a Magisk-rooted device:

    adb push 99-mtp-time.sh /data/adb/service.d/99-mtp-time.sh
    adb shell chmod 0755 /data/adb/service.d/99-mtp-time.sh

The service starts after /data is mounted.  Network time correction, when
available, runs afterwards and supersedes the restored value.  This is a
portable userspace fallback; it does not change the RTC ownership rules.

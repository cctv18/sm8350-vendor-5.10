# MtpService MTP storage dedupe patch

Windows showed each MTP volume twice on the MTP8350 Android 11
userspace: internal storage, SD card and the USB1 mass-storage volume
appeared with two storage IDs each (10001/40001, 20001/50001,
30001/60001), while `sm list-volumes all` reported only three real
volumes.

Root cause: `MtpService$1.onStorageStateChanged` re-adds a volume when
the framework replays the same state.  The primary volume gets a second
`mounted -> mounted` callback, and the public volumes get
`unmounted -> checking -> mounted` after their first mount.  Framework
`android.mtp.MtpDatabase.addStorage()` does not deduplicate; every call
creates a new `MtpStorage` and appends it to `MtpServer`, and
`MtpStorageManager.addMtpStorage()` keeps every generated storage ID.

The patch keeps a static `HashSet` of volume paths inside MtpService:

* `addStorage()` registers the volume path and returns early when the
  path was already added;
* `removeStorage()` forgets the path so a later re-mount still works;
* `startServer()` clears the set when a new MtpServer is created.

The APK is signed with the AOSP media key so it keeps the
`android.media` shared user ID of the stock package.

## Files

* `MtpService_dedupe.patch` - patch against the apktool smali tree of the
  stock Android 11 `MtpService.apk`.
* `build_mtpservice.sh` - decode, patch, rebuild, align and sign.
* `prebuilt/MtpService.apk` - patched APK used for the MTP8350
  qualification.  SHA-256 is recorded in the baseline qualification
  directory.

## Build

```
MEDIA_PK8=/path/media.pk8 MEDIA_CERT=/path/media.x509.pem \
  ./build_mtpservice.sh /path/MtpService.apk MtpService_patched.apk
```

`apktool.jar` 2.9.3 and Android build-tools 33.0.2 were used for the
qualified build.  The media key pair comes from the AOSP
`platform_build` release keys.

## Install

Because the package is a priv-app with `sharedUserId="android.media"`,
`adb install` fails for the streamed update.  Push the APK and install
it as root:

```
adb push MtpService_patched.apk /data/local/tmp/
adb shell su -c 'pm install -r -d /data/local/tmp/MtpService_patched.apk'
```

## Verification

```
adb shell 'sm list-volumes all'        # three volumes
adb shell 'dumpsys package com.android.mtp | grep versionCode'
# Windows Explorer -> device -> exactly three storage roots
# copy a file in and out, compare SHA-256 on both sides
```

Restarting only `com.android.mtp` does not clear duplicates that already
exist in a live MtpServer; reboot or recreate the server after installing
the patched APK.
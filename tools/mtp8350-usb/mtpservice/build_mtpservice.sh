#!/bin/sh
# Rebuild the MTP8350 MtpService storage-dedupe APK.
# usage: build_mtpservice.sh <stock MtpService.apk> [output.apk] [apktool.jar]
set -e

APK=${1:?stock MtpService.apk required}
OUT=${2:-MtpService_patched.apk}
TOOL=${3:-apktool.jar}
HERE=$(cd "$(dirname "$0")" && pwd)

: "${MEDIA_PK8:?set MEDIA_PK8 to the AOSP media private key}"
: "${MEDIA_CERT:?set MEDIA_CERT to the AOSP media certificate}"

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

java -jar "$TOOL" d -f -o "$WORK/decoded" "$APK"
( cd "$WORK/decoded" && patch -p1 < "$HERE/MtpService_dedupe.patch" )
java -jar "$TOOL" b "$WORK/decoded" -o "$WORK/unsigned.apk"

if command -v zipalign >/dev/null 2>&1; then
    zipalign -f -p 4 "$WORK/unsigned.apk" "$WORK/aligned.apk"
else
    cp "$WORK/unsigned.apk" "$WORK/aligned.apk"
fi

apksigner sign \
    --key "$MEDIA_PK8" \
    --cert "$MEDIA_CERT" \
    --min-sdk-version 30 \
    --v1-signing-enabled true \
    --v2-signing-enabled true \
    --out "$OUT" \
    "$WORK/aligned.apk"

apksigner verify --print-certs "$OUT"
#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
if (( $# != 8 )); then
    echo "usage: $0 KERNEL CLANG STOCK_BOOT STOCK_VENDOR_BOOT STOCK_VENDOR MODULES AVBTOOL OUTPUT_DIR" >&2
    exit 64
fi
src=$(cd -- "$(dirname -- "$0")" && pwd -P)
kernel=$(realpath -e -- "$1")
clang=$(realpath -e -- "$2")
boot=$(realpath -e -- "$3")
vendor_boot=$(realpath -e -- "$4")
vendor=$(realpath -e -- "$5")
modules=$(realpath -e -- "$6")
avbtool=$(realpath -e -- "$7")
out=$(realpath -m -- "$8")
test -x "$clang"; test -f "$boot"; test -f "$vendor_boot"; test -f "$vendor"; test -f "$avbtool"
for tool in cc git readelf python3 mke2fs debugfs e2fsck fec; do command -v "$tool" >/dev/null; done
mkdir -- "$out"
cd -- "$out"
mkdir wrapper carrier vendor-work vendor-boot-work
(
    cd wrapper
    git -C "$kernel" show 'HEAD:arch/arm64/include/uapi/asm/fcntl.h' > arm64-fcntl.h
    git -C "$kernel" show 'HEAD:include/uapi/asm-generic/fcntl.h' > generic-fcntl.h
    printf '%s\n' '#include "loop-init.c"' > check.c
    printf '#define EXPECT_NOFOLLOW %s\n#define EXPECT_CLOEXEC %s\n' \
        "$(awk '$1=="#define" && $2=="O_NOFOLLOW" {print $3;exit}' arm64-fcntl.h)" \
        "$(awk '$1=="#define" && $2=="O_CLOEXEC" {print $3;exit}' generic-fcntl.h)" >> check.c
    printf '%s\n' '_Static_assert(read_flags == (EXPECT_NOFOLLOW | EXPECT_CLOEXEC), "read_flags mismatch for MTP8350 ARM64 UAPI");' >> check.c
    "$clang" --target=aarch64-linux-gnu -ffreestanding -I "$src" -fsyntax-only check.c
    echo ARM64_UAPI_FLAG_MATCH
    cc -Wall -Wextra -Werror -DTEST_MOCK -I "$src" "$src/test-loop-init-reset-argv.c" -o test-loop-init
    (ulimit -c 0; ./test-loop-init)
    "$clang" --target=aarch64-linux-gnu -fuse-ld=lld -static -ffreestanding -fno-stack-protector \
        -fno-pic -nostdlib -Wall -Wextra -Werror -O2 -Wl,-e,_start "$src/loop-init.c" -o mtp-loop-init-arm64
    readelf -h mtp-loop-init-arm64 | grep -E 'Type:.*EXEC|Machine:.*AArch64|Entry point'
    if readelf -lW mtp-loop-init-arm64 | grep -qE 'INTERP|DYNAMIC'; then exit 3; fi
    sha256sum mtp-loop-init-arm64
)
(
    cd carrier
    mke2fs -q -t ext4 -b 4096 -N 256 -O ^has_journal,^orphan_file,^metadata_csum_seed -m 0 \
        -L mtp_modules -U 0a730144-6bfe-42cc-bd68-fb2c05c6d0bb -d "$modules" modules.ext4 72M
    python3 -B "$src/label-carrier.py" "$modules" "$src/module-hashes.json"
    e2fsck -fn modules.ext4
)
(
    cd vendor-work
    python3 -B "$src/isolate-vendor.py" "$vendor" "$src/module-hashes.json" "$avbtool" \
        ad49341f8fa71591288a7f454c2d70483591a61d8be46845ff860fa367b7e93d
)
(
    cd vendor-boot-work
    python3 -B "$src/pack-vendor-boot.py" "$vendor_boot" "$boot" "$out/wrapper/mtp-loop-init-arm64" \
        "$out/carrier/modules.ext4" "$avbtool" "$out/vendor-work/isolation.json" "$out/vendor-work/modified/vendor.img"
)
ln -- vendor-work/modified/vendor.img vendor.img
ln -- vendor-boot-work/vendor_boot.img vendor_boot.img
cp -- vendor-boot-work/pair.json pair.json
sha256sum vendor.img vendor_boot.img pair.json > SHA256SUMS.txt
sha256sum -c SHA256SUMS.txt

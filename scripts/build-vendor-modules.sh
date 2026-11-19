#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
#
# Build the MTP8350 vendor modules against a prepared msm-5.4 tree.
#
# The kernel checkout must already contain the links described in BUILD.md
# and must have been built once (Image and Module.symvers present).
#
# Required environment:
#   KERNEL_DIR  path to the msm-5.4 checkout
#   KERNEL_OUT  path to its out-of-tree build directory
#   CLANG_DIR   path to Android clang r383902b1
#   JOBS        optional parallelism (default 4)
set -euo pipefail

: "${KERNEL_DIR:?set KERNEL_DIR}"
: "${KERNEL_OUT:?set KERNEL_OUT}"
: "${CLANG_DIR:?set CLANG_DIR}"
JOBS=${JOBS:-4}

vendor=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
out=${1:-$PWD/vendor-modules}
mkdir -p "$out"

export PATH="$CLANG_DIR/bin:$PATH"
export ARCH=arm64 LLVM=1 LLVM_IAS=1 CROSS_COMPILE=aarch64-linux-gnu-
export KBUILD_BUILD_VERSION=1 KBUILD_BUILD_USER=lnxbuild
export KBUILD_BUILD_HOST=las-colo23-m8-3-02
export KBUILD_BUILD_TIMESTAMP='Thu May 20 11:45:57 PDT 2021'
export KCONFIG_NOTIMESTAMP=1

kmake() { make -C "$KERNEL_DIR" O="$KERNEL_OUT" -j"$JOBS" "$@"; }
collect() {
	local dir=$1
	find "$dir" -type f -name '*.ko' -print0 |
		while IFS= read -r -d '' ko; do
			"$CLANG_DIR/bin/llvm-strip" --strip-debug -o "$out/$(basename "$ko")" "$ko"
		done
}

kmake M="$KERNEL_DIR/techpack/audio" modules AUDIO_ROOT="$KERNEL_DIR/techpack/audio"
collect "$vendor/audio-kernel"

kmake M="$KERNEL_DIR/techpack/camera" modules MODNAME=camera \
	CAMERA_KERNEL_ROOT="$vendor/camera-kernel" KERNEL_ROOT="$KERNEL_DIR"
collect "$vendor/camera-kernel"

kmake M="$KERNEL_DIR/techpack/display" modules CONFIG_DRM_MSM=m
collect "$vendor/display-r5"

kmake M="$vendor/datarmnet/core" modules CONFIG_RMNET_CORE=m CONFIG_RMNET_CTL=m
kmake M="$vendor/datarmnet-ext/offload" modules CONFIG_RMNET_OFFLOAD=m \
	RMNET_CORE_INC_DIR="$vendor/datarmnet/core" \
	KBUILD_EXTRA_SYMBOLS="$vendor/datarmnet/core/Module.symvers"
kmake M="$vendor/datarmnet-ext/shs" modules CONFIG_RMNET_SHS=m \
	RMNET_CORE_INC_DIR="$vendor/datarmnet/core" \
	KBUILD_EXTRA_SYMBOLS="$vendor/datarmnet/core/Module.symvers"
collect "$vendor/datarmnet"
collect "$vendor/datarmnet-ext"

kmake M="$vendor/securemsm/seccam_driver" modules
collect "$vendor/securemsm/seccam_driver"

# WLAN: the MTP8350 uses WCN6855 (QCA6490, PCI id 0x1103).  The config path
# uses the stock wlan lookup prefix when DYNAMIC_SINGLE_CHIP is wlan.
# Build the alternate chip modules with their own transport selectors.
wlan_variant() {
	local name=$1 dev=$2 profile=$3
	shift 3
	local wlan="$vendor/qcacld-3.0" fw="$vendor/fw-api" includes=
	while IFS= read -r -d '' d; do includes+=" -I$d"; done < <(
		find "$vendor/qca-wifi-host-cmn" "$fw" "$wlan" -type d -name inc -print0)
	while IFS= read -r -d '' d; do includes+=" -I$d"; done < <(
		find "$vendor/qca-wifi-host-cmn/utils" -type d -print0)
	make -C "$KERNEL_DIR" O="$KERNEL_OUT" M="$wlan" clean >/dev/null 2>&1 || true
	kmake M="$wlan" modules MODNAME=wlan DEVNAME="$dev" \
		WLAN_ROOT="$wlan" \
		WLAN_COMMON_ROOT=cmn WLAN_COMMON_INC="$wlan/cmn" \
		WLAN_FW_API="$fw" CONFIG_QCA_CLD_WLAN_PROFILE="$profile" \
		CONFIG_QCA_CLD_WLAN=m CONFIG_QCA_WIFI_2_0=1 \
		CONFIG_ICNSS2=n CONFIG_ICNSS2_MODULE=n CONFIG_CNSS2=y \
		CONFIG_INTERFACE_MGR=y CONFIG_BUILD_TAG=y \
		CLD_IDS=Ia1463c9197,I0f3d6f8dd7 CMN_IDS= KCFLAGS="$includes" "$@"
	"$CLANG_DIR/bin/llvm-strip" --strip-debug -o "$out/$name" "$wlan/wlan.ko"
}

wlan_variant qca_cld3_wlan.ko wlan default \
	DYNAMIC_SINGLE_CHIP=wlan CONFIG_HIF_PCI=y CONFIG_CNSS_QCA6490=y
wlan_variant qca_cld3_qca6390.ko qca6390 qca6390 \
	CONFIG_HIF_PCI=y CONFIG_CNSS_QCA6390=y
wlan_variant qca_cld3_qca6750.ko qca6750 default \
	CONFIG_ROME_IF=ipci CONFIG_HIF_IPCI=y CONFIG_HIF_PCI=n CONFIG_CNSS_QCA6750=y

echo "vendor modules written to $out"
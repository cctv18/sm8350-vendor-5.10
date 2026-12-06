#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Rebuild a vendor_boot image around an updated vendor ramdisk.

The vendor ramdisk carries the first-stage module store and the loop
carrier that exposes it as /vendor/lib/modules.  The boot header, the
embedded DTB and the partition geometry are taken from a reference image
so that only the ramdisk payload changes.
"""
import argparse
import gzip
import hashlib
import io
import json
import struct
import subprocess
from pathlib import Path

PAGE = 4096
HDR = 2112
MAGIC = b"VNDRBOOT"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def align(value, base=PAGE):
    return (value + base - 1) & ~(base - 1)


def parse_header(blob):
    magic, version, page, kernel_addr, ramdisk_addr, ramdisk_size = \
        struct.unpack_from("<8s5I", blob, 0)
    if magic != MAGIC or version != 3 or page != PAGE:
        raise SystemExit("reference vendor_boot header is not VNDRBOOT v3")
    header_size, dtb_size = struct.unpack_from("<II", blob, 2096)
    if header_size != HDR:
        raise SystemExit("unexpected vendor_boot header size")
    cmdline = blob[28:2076].split(b"\0", 1)[0]
    return {
        "version": version, "page": page, "kernel_addr": kernel_addr,
        "ramdisk_addr": ramdisk_addr, "cmdline": cmdline,
        "dtb_size": dtb_size,
        "dtb_addr": struct.unpack_from("<Q", blob, 2104)[0],
    }


def compose(root):
    out = io.BytesIO()
    proc = subprocess.run(
        ["cpio", "-o", "-H", "newc", "--quiet", "--owner", "0:0"],
        cwd=root, input=b"", stdout=subprocess.PIPE, check=True)
    out.write(proc.stdout)
    return out.getvalue()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--reference", required=True)
    ap.add_argument("--ramdisk-root", required=True)
    ap.add_argument("--output", required=True)
    ap.add_argument("--report", required=True)
    args = ap.parse_args()

    ref = Path(args.reference)
    raw = ref.read_bytes()
    hdr = parse_header(raw)
    size = len(raw)

    rd_off = PAGE
    ref_dtb_off = align(rd_off + struct.unpack_from("<I", raw, 24)[0])
    dtb = raw[ref_dtb_off:ref_dtb_off + hdr["dtb_size"]]
    if len(dtb) != hdr["dtb_size"] or dtb[:4] != b"\xd0\x0d\xfe\xed":
        raise SystemExit("reference DTB region is not a flattened device tree")

    # Deterministic archive: drop cpio metadata that varies per build host.
    files = subprocess.run(
        ["find", ".", "-mindepth", "1"],
        cwd=args.ramdisk_root, text=True, capture_output=True, check=True)
    listing = sorted(p[2:] for p in files.stdout.splitlines())
    spec = "\n".join(listing) + "\n"
    proc = subprocess.run(
        ["cpio", "-o", "-H", "newc", "--quiet", "--owner", "0:0", "--reproducible"],
        cwd=args.ramdisk_root, input=spec.encode(), stdout=subprocess.PIPE,
        check=True)
    cpio = proc.stdout
    packed = gzip.compress(cpio, compresslevel=9, mtime=0)

    dtb_off = align(rd_off + len(packed))
    if dtb_off + len(dtb) > size:
        raise SystemExit("vendor_boot partition too small for ramdisk and dtb")

    header = bytearray(raw[:PAGE])
    struct.pack_into("<I", header, 24, len(packed))
    image = bytearray(size)
    image[:PAGE] = header
    image[rd_off:rd_off + len(packed)] = packed
    image[dtb_off:dtb_off + len(dtb)] = dtb
    if any(image[rd_off + len(packed):dtb_off]):
        raise SystemExit("ramdisk/dtb padding is not zero")
    Path(args.output).write_bytes(image)

    readback = Path(args.output).read_bytes()
    rmagic, rver, rpage, _, _, rsize = struct.unpack_from("<8s5I", readback, 0)
    rcmd = readback[28:2076].split(b"\0", 1)[0]
    if (rmagic, rver, rpage, rsize) != (MAGIC, 3, PAGE, len(packed)):
        raise SystemExit("header readback mismatch")
    if rcmd != hdr["cmdline"]:
        raise SystemExit("cmdline readback mismatch")
    if readback[dtb_off:dtb_off + len(dtb)] != dtb:
        raise SystemExit("dtb readback mismatch")
    if readback[:PAGE] != bytes(header):
        raise SystemExit("header page readback mismatch")
    if gzip.decompress(readback[rd_off:rd_off + len(packed)]) != cpio:
        raise SystemExit("ramdisk readback mismatch")

    report = {
        "status": "offline rebuilt vendor_boot; board verification pending",
        "source_image_sha256": sha256(ref),
        "output_image_sha256": sha256(args.output),
        "size": size,
        "ramdisk_compressed_bytes": len(packed),
        "ramdisk_cpio_bytes": len(cpio),
        "dtb_bytes": len(dtb),
        "dtb_offset": dtb_off,
        "cmdline": hdr["cmdline"].decode(),
        "file_count": len(listing),
        "modules_load_entries": sum(
            1 for line in Path(args.ramdisk_root, "lib/modules/modules.load")
            .read_text().splitlines() if line.strip()),
    }
    Path(args.report).write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()

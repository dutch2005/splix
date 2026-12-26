#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Run python3 tests/jbig-band.py optimized/rastertoqpdl (JBIG enabled)."""

import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile


def raster(color):
    # Big-endian uncompressed CUPS Raster v3. The first marked row fits in
    # a small packet. The noisy K (mono) or M (color) band does not.
    colors = 4 if color else 1
    header = bytearray(1796)
    struct.pack_into(">2I", header, 276, 600, 600)
    struct.pack_into(">I", header, 340, 1)
    struct.pack_into(">2I", header, 352, 612, 792)
    struct.pack_into(">9I", header, 372, 1024, 384, 0, 1, 1, 128 * colors,
                     1 if color else 0, 6 if color else 3, 0x15)
    struct.pack_into(">I", header, 420, colors)
    pixels = bytearray(128 * colors * 384)
    pixels[0] = 128
    random_bytes = random.Random(15)
    for y in range(128, 384):
        # A nonempty C plane is registered before the M plane fails.
        start = y * 128 * colors
        if color:
            pixels[start] = 128
            start += 128
        pixels[start:start + 128] = random_bytes.getrandbits(1024).to_bytes(128, "big")
    return b"RaS3" + header + pixels


def check(binary, ppd, color, limit):
    ppd.write_text(f'''*PPD-Adobe: "4.3"
*FileVersion: "2.0.0"
*Manufacturer: "Test"
*ModelName: "JBIG"
*ColorDevice: {color}
*ColorModel: {"CMYK" if color else "Gray"}
*QPDL BandSize: "128"
*QPDL QPDLVersion: "5"
*QPDL PacketSize: "{limit}"
*General DocHeaderValues: "<0><0><1>"
*PJL BeginPJL: "<1B>%-12345X"
*PJL EndPJL: "<09><1B>%-12345X"
*DefaultInputSlot: Auto
*OpenUI *PageSize: PickOne
*DefaultPageSize: Letter
*PageSize Letter: "<</PageSize[612 792]>>setpagedevice"
*CloseUI: *PageSize
*ImageableArea Letter: "12 12 600 780"
*PaperDimension Letter: "612 792"
''', encoding="ascii")
    job = subprocess.run([binary, "1", "test", "JBIG", "1", ""],
                         env=dict(os.environ, PPD=str(ppd), LC_ALL="C"), input=raster(color),
                         stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=15)
    _, marker, body = job.stdout.partition(b"@PJL ENTER LANGUAGE = QPDL\n")
    trailer = b"\t\x1b%-12345X"
    errors = job.stderr.count(b"Insufficient buffer space to store BIE (0x15)")
    counted = b"PAGE: 1 1" in job.stderr
    if limit == 1:
        valid = errors == 1 and job.returncode == 4 and not counted and body == trailer
    else:
        expected = [4, 1, 2, 3] if color else [4]
        data = body[17 + 40:]  # Page header, auxiliary record and BIH.
        planes = []
        while len(data) >= 12 and data[0] == 12 and data[7] == 0x15:
            planes.append(data[6])
            length = int.from_bytes(data[8:12], "big")
            data = data[12 + length:]
        valid = (not errors and job.returncode == 0 and counted and
                 data == b"\x01\x00\x01" + trailer and planes == expected * 4)
    print(f'{"CMYK" if color else "K"} {limit} KiB: status={job.returncode}, '
          f'overflow_messages={errors}, counted={counted}, body={len(body)} bytes')
    return bool(marker and valid)


with tempfile.TemporaryDirectory() as tmp:
    results = [check(sys.argv[1], Path(tmp) / "test.ppd", color, limit)
               for color in (False, True) for limit in (512, 1)]
    sys.exit(0 if all(results) else 1)

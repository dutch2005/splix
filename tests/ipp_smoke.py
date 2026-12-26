# SPDX-License-Identifier: GPL-2.0-only
"""Loopback IPP test against a real PAPPL process and file-backed devices."""
import argparse
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import time


def pwg_page(color, duplex, pages, top):
    """Letter, 600 dpi, different bar positions on the two sides. PWG 5102.4."""
    header = bytearray(1796)
    header[:9] = b"PwgRaster"
    channels, space = (3, 19) if color else (1, 18)  # sRGB or sGray
    struct.pack_into(">I", header, 272, int(duplex))
    struct.pack_into(">2I", header, 276, 600, 600)  # HWResolution
    struct.pack_into(">I", header, 340, 1)  # NumCopies
    struct.pack_into(">2I", header, 352, 612, 792)  # PageSize in points
    struct.pack_into(">8I", header, 372, 5100, 6600, 0, 8, 8 * channels,
                     5100 * channels, 0, space)
    struct.pack_into(">I", header, 420, channels)
    struct.pack_into(">7I", header, 452, pages, 1, 1, 0, 0, 5100, 6600)
    struct.pack_into("64s", header, 1732, b"na_letter_8.5x11in")

    # Each run and each row repeats 100 times (counts are stored minus one).
    paper = b"\x63" + b"\xff" * channels
    black = b"\x63" + b"\x00" * channels
    cyan_magenta_yellow = bytes.fromhex("63 00ffff 63 ff00ff 63 ffff00")
    bars = (cyan_magenta_yellow if color else black * 3) + black
    blank = b"\x63" + paper * 51
    marked = b"\x63" + paper * 23 + bars + paper * 24
    return header + blank * top + marked * 2 + blank * (64 - top)


def check_bands(records, jbig, color, first_band):
    """The 200 marked lines occupy two 128-row bands after margin removal."""
    count = 0
    size = 12 if jbig else 11
    for band in [first_band, first_band + 1]:
        for plane in ([4, 1, 2, 3] if color else [4]):
            # 0x15 uses byte width aligned to 256 pixels, 0x11 uses bit width.
            prefix = struct.pack(">BBHH", 12, band, 640 if jbig else 5104, 128)
            prefix += bytes([plane, 0x15]) if jbig else b"\x11"
            if not records.startswith(prefix):
                raise ValueError(f"Bad band header for band {band}, plane {plane}")
            length = int.from_bytes(records[size-4:size], "big")
            body = records[size:size+length]
            checksum = int.from_bytes(body[-4:], "big")
            if len(body) != length or length <= 4 or sum(body[:-4]) % 2**32 != checksum:
                raise ValueError(f"Bad length or checksum for band {band}, plane {plane}")
            count += 1
            records = records[size+length:]
    if not records.startswith(b"\x01\x00\x01"):
        raise ValueError("Missing single-copy QPDL page footer or unexpected extra bands")
    return records[3:], count


def check_qpdl(data, model, modes):
    """Verify page order, media, duplex, all color planes and UEL delimiters."""
    uel = b"\x1b%-12345X"
    jbig = model in ("ml1670", "clp315")
    duplex = model == "ml3051nd"
    version = {"ml2010": 2, "ml3051nd": 3, "ml1670": 5, "clp315": 5}[model]
    pjl, marker, page = data.partition(b"@PJL ENTER LANGUAGE = QPDL\n")
    if not pjl.startswith(uel) or not marker:
        raise ValueError("Missing PJL framing")
    if model == "clp315":
        if b"@PJL SET COLORMODE=COLOR\n" not in pjl:
            raise ValueError("Missing CLP-315 color setting")
    elif b"@PJL SET COLORMODE=" in pjl:
        raise ValueError("Unexpected color command for a monochrome device")
    if jbig and b"@PJL SET RESOLUTION=600\n@PJL SET IMAGEQUALITY=0\n" not in pjl:
        raise ValueError("Wrong PJL resolution for JBIG")
    if duplex:
        if b"@PJL SET DUPLEX=ON\n@PJL SET BINDING=LONGEDGE\n" not in pjl:
            raise ValueError("Missing long-edge binding")
    elif b"@PJL SET DUPLEX=OFF\n" not in pjl:
        raise ValueError("Missing simplex setting")
    bands = 0
    for i, color in enumerate(modes):
        # Letter is 2550 by 3300 in the printer's 1/300-inch units.
        header = struct.pack(">BBHBHH", 0, 6, 1, 0, 2550, 3300)
        header += bytes([1, 0, int(not jbig), int(duplex and i == 0), 0, version, 1, 6])
        if not page.startswith(header):
            raise ValueError(f"Wrong QPDL page {i+1} geometry, sides or device settings")
        records = page[17:]
        if jbig:
            # QPDL records 0x13 and 0x14 introduce a one-plane, padded JBIG band.
            if (not records.startswith(b"\x13\x00\x00\x00\x23\x15") or
                    records[15:28] != struct.pack(">B4BII", 20, 0, 0, 1, 0, 5120, 128)):
                raise ValueError("Invalid JBIG header or band geometry")
            records = records[40:]  # Auxiliary records and 20-byte JBIG BIH
        page, count = check_bands(records, jbig, color, [24, 13][i])
        bands += count
    if page != b"\t" + uel:
        raise ValueError("Missing PJL footer or extra print data")
    print(f"Verified {bands} band records, {len(data)} bytes of QPDL", flush=True)


def wait_ready(server, log):
    # Do not consume a connection probing readiness. PAPPL 1.4.13 can pause
    # accepts for an entire poll interval between successive connections.
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline and server.poll() is None:
        if b"Starting system." in log.read_bytes():
            return
        time.sleep(0.05)
    raise RuntimeError(f"PAPPL server failed to start (exit {server.poll()})")


def run(app, root, model, mode):
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        port = sock.getsockname()[1]
    # PAPPL uses SNAP_COMMON for the state file and root socket, TMPDIR
    # for the per-user socket. Avoid automatic discovery on first launch.
    env = dict(os.environ, HOME=str(root), XDG_CONFIG_HOME=str(root),
               SNAP_COMMON=str(root), TMPDIR=str(root))
    (root / f"{app.name}.state").touch()
    uri = f"ipp://127.0.0.1:{port}/ipp"
    command = [app, "server", "-o", "listen-hostname=127.0.0.1",
               "-o", f"server-port={port}", "-o", "server-options=no-web-interface,no-tls",
               "-o", "log-level=debug", "-o", "log-file=-"]
    log = root / "server.log"
    with log.open("wb") as stream:
        server = subprocess.Popen(command, env=env, cwd=root, stdout=stream, stderr=stream)
        try:
            wait_ready(server, log)
            duplex = model == "ml3051nd"
            # First-page gray followed by sRGB must still enable color in PJL.
            modes = [False, True] if mode == "auto" else [mode == "color"] * (2 if duplex else 1)
            spool = root / f"{model}.qpdl"
            spool.touch()  # PAPPL requires an existing, writable file URI.
            raster = root / f"{model}.pwg"
            raster.write_bytes(b"RaS2" + b"".join(
                pwg_page(color, duplex, len(modes), [32, 18][i]) for i, color in enumerate(modes)))
            subprocess.run(["ipptool", "-t", "-T", "15", "-V", "2.0", "-f", raster,
                            "-d", f"system={uri}/system", "-d", f"model={model}",
                            "-d", f"device={spool.as_uri()}",
                            "-d", "sides=two-sided-long-edge" if duplex else "sides=one-sided",
                            "-d", f"pages={len(modes)}", "-d", f"mode={mode}",
                            "-d", "raster=srgb_8" if any(modes) else "raster=sgray_8",
                            f"{uri}/print/{model}", Path(__file__).resolve().with_suffix(".test")],
                           env=env, cwd=root, check=True, timeout=30)
            check_qpdl(spool.read_bytes(), model, modes)
        except Exception:
            print(log.read_text(errors="replace")[-8000:], file=sys.stderr)
            raise
        finally:
            server.terminate()
            try:
                server.wait(timeout=5)
            except subprocess.TimeoutExpired:
                server.kill()
                server.wait()
    if server.returncode:
        print(log.read_text(errors="replace")[-8000:], file=sys.stderr)
        raise RuntimeError(f"PAPPL server exited with {server.returncode}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", type=Path)
    parser.add_argument("--no-jbig", action="store_true")
    args = parser.parse_args()
    cases = [("ml2010", "monochrome"), ("ml3051nd", "monochrome")]
    if not args.no_jbig:
        cases.extend([("ml1670", "monochrome"), ("clp315", "color"), ("clp315", "auto")])
    for driver, print_mode in cases:
        with tempfile.TemporaryDirectory(prefix="splix-ipp-") as directory:
            run(args.app.resolve(), Path(directory), driver, print_mode)

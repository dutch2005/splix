# Building and testing SpliX

## Native IPP application

Use CMake 3.25 or newer, a C++23 compiler and library with `std::expected`
and `std::format` (tested with GCC 14), pkg-config, PAPPL 1.3 or newer,
the matching libcups headers, and JBIG-KIT. Use one libcups ABI per build.
The default build includes tests and needs GoogleTest, Python 3 and ipptool.

On Debian 13, including a native arm64 host, run the following from the source
directory. Limit parallelism to fit the available memory.

```sh
sudo apt install build-essential cmake pkg-config libpappl-dev libcups2-dev \
  libjbig-dev cups-ipp-utils libgtest-dev python3 file
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure --no-tests=error
build/splix-printer-app drivers
```

For an application-only build add `-DBUILD_TESTING=OFF` at configure time.
For libcups 3 use a PAPPL build linked to libcups 3 and point
`PKG_CONFIG_PATH` at that installation. Use a fresh build directory when
changing the libcups ABI.

To stage the single executable for inspection without system changes, run
`DESTDIR="$PWD/stage" cmake --install build --prefix /usr`. To package a
Debian build, run `(cd build && cpack -G DEB)`. The native package is named
`splix-printer-app`. Installation does not start a service or migrate queues.

## Local queue setup

Use an unprivileged user with access to the printer. Check existing queues
with `lpstat -v` before starting. PAPPL may discover and add local printers
on first launch. Arrange exclusive access to the USB device first. Keep
the previous queue configuration for rollback.

```sh
build/splix-printer-app server -o listen-hostname=127.0.0.1 -o server-port=8631
```

Check the local PAPPL web interface at `http://127.0.0.1:8631/` for any
auto-added queues. In another terminal, inspect available devices.

```sh
build/splix-printer-app devices
```

If the printer has not already been added, set `DEVICE_URI` to the exact URI
reported by `devices`. For a confirmed Samsung ML-1670, use the following
command. Choose a different driver ID from `drivers` for other models.

```sh
build/splix-printer-app add -u ipp://127.0.0.1:8631/ipp/system \
  -d ml1670 -m ml1670 -v "${DEVICE_URI:?Set DEVICE_URI first}"
```

Use the printer URI reported by PAPPL for the driverless client queue.
For the example above this is `ipp://127.0.0.1:8631/ipp/print/ml1670`.
The example binds to loopback. Before sharing on a network, configure
authentication, TLS, listener addresses and firewall rules for your site.
Avoid running two queues that can write to the same USB device at once.

## Print capabilities and limits

- Use an IPP client that can render PWG Raster. The SpliX callbacks take
  8-bit grayscale and, on color models, 8-bit sRGB. They do not implement
  direct PDF or PostScript interpretation.
- The application exposes 13 common media sizes, defaults to A4 at 600 dpi,
  and offers automatic duplex only on profiles that support it. It does
  not orchestrate a manual sheet-reinsertion pass or apply ICC profiles.
- The ML-1670 uses QPDL 5 and JBIG compression (0x15). Keep JBIG enabled.
  `-DDISABLE_JBIG=ON` leaves 91 profiles and omits the ML-1670.
- Identify-Printer displays the queue ID and model on the server console.
  No printer light or sound is controlled.
- If successive connections stall on PAPPL 1.4.13, check the upstream
  [listener fix](https://github.com/michaelrsweet/pappl/pull/457).
- Verify media alignment, darkness, margins, paper feed and any duplex
  hardware on the real device before replacing a production queue.

## Optional classic queues

On libcups 2 only, `-DSPLIX_LEGACY_FILTERS=ON` also builds `rastertoqpdl`
and `pstoqpdl` and installs the existing compatibility PPDs. These drivers
use the old queue interface. The PostScript wrapper needs `gstoraster`
from cups-filters. This option is off by default. It does not generate
PPDs for new profiles. Prefer the native application for new queues.

## Test configurations

```sh
cmake --preset linux-asan -DSPLIX_LEGACY_FILTERS=ON
cmake --build build-asan --parallel 2
ctest --test-dir build-asan --output-on-failure --no-tests=error

cmake -S . -B build-reduced -DDISABLE_JBIG=ON -DDISABLE_THREADS=ON
cmake --build build-reduced --parallel 2
ctest --test-dir build-reduced --output-on-failure --no-tests=error
```

The IPP integration test starts isolated loopback servers, creates temporary
file-backed queues, checks advertised capabilities and unsupported resolutions,
submits PWG Raster, and checks completed jobs and QPDL output. The suite also
checks all model and media mappings and encodes a nonblank page per profile.
This is software regression coverage. It does not establish IPP Everywhere
certification or physical printer compatibility.

For reproducible packages on an amd64 Docker host, use
`bash tests/run_tests_docker.sh amd64`. Target choices also include
`arm64`, `armhf`, `i386` and `riscv64`. Cross builds check the installed
files, architecture and runtime dependencies. Run the tests on native
hardware or under emulation separately.

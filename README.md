# SpliX Printer Application

SpliX gives SPL2 and SPLc laser printers an IPP interface. Run
`splix-printer-app` on the host connected to the printer. Clients send
PWG Raster over IPP and the application converts each page to the printer's
SPL/QPDL protocol using PAPPL and the SpliX compression library.

The default build uses C++23, CMake and pkg-config. It works with PAPPL built
against libcups 2 or libcups 3. It installs one application with a compiled
catalogue of 104 profiles. No PPD compiler, filter chain, Ghostscript process
or external raster converter is required by that application.

## Quick start on Debian 13

```sh
sudo apt install build-essential cmake pkg-config libpappl-dev libcups2-dev \
  libjbig-dev cups-ipp-utils libgtest-dev python3 file
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure --no-tests=error
build/splix-printer-app drivers
```

See [Building and testing](BUILDING.md) for queue setup, migration, packaging
and limitations. The tests use temporary, file-backed devices. They do not
send a physical print job.

For a **Samsung ML-1670**, keep JBIG enabled and select `ml1670`. The
`ml1660` profile uses a different engine. If a USB identifier is ambiguous,
check the printer label before selecting a profile. [Upstream issue
#21](https://github.com/OpenPrinting/splix/issues/21) documents the error
caused by selecting the wrong engine.

## Printer profiles

This list covers the compiled profiles. Automated output tests cannot verify
every firmware revision. Early SPL1 devices such as ML-12xx and ML-14xx are
outside the scope of this driver.

| Manufacturer | Model         |
| ------------ | ------------- |
| Samsung | SCX-4100           |
|         | SCX-4200           |
|         | SCX-4216F          |
|         | SCX-4300           |
|         | SCX-4500           |
|         | SCX-4521F          |
|         | SF-565P            |
|         | ML-1510            |
|         | ML-1520            |
|         | ML-1610            |
|         | ML-1710            |
|         | ML-1740            |
|         | ML-1750            |
|         | ML-2571            |
|         | ML-2250            |
|         | ML-2251            |
|         | ML-3471ND          |
|         | ML-3560            |
|         | ML-2150            |
|         | ML-2550            |
|         | ML-1630            |
|         | ML-1640            |
|         | ML-2010            |
|         | ML-2015            |
|         | ML-2240            |
|         | ML-2510            |
|         | ML-1660            |
|         | ML-1910            |
|         | ML-2525            |
|         | ML-2525W           |
|         | ML-2580            |
|         | ML-2580N           |
|         | ML-3050            |
|         | ML-3051            |
|         | ML-3310            |
|         | SCX-3200           |
|         | SCX-3400           |
|         | SCX-4600           |
|         | SCX-4623f          |
|         | SCX-4623fw         |
|         | ML-2160            |
|         | ML-3051ND          |
|         | ML-3310ND          |
|         | SCX-5330N          |
|         | SCX-5530FN         |
|         | ML-1860            |
|         | ML-1670            |
|         | ML-1865            |
|         | ML-1915            |
|         | ML-2165            |
|         | M2020 Series       |
|         | ML-1865W Series    |
|         | M2070 Series       |
|         | M262x 282x Series  |
|         | M267x 287x Series  |
|         | M283x Series       |
|         | CLP-500            |
|         | CLP-550            |
|         | CLP-510            |
|         | CLP-200            |
|         | CLP-600            |
|         | CLX-2170           |
|         | CLP-300            |
|         | CLP-310N           |
|         | CLX-216X           |
|         | CLX-3160           |
|         | CLP-310            |
|         | CLP-315            |
| Xerox   | WorkCentre 3119    |
|         | WorkCentre PE16    |
|         | WorkCentre PE114e  |
|         | Phaser 3115        |
|         | Phaser 3116        |
|         | Phaser 3120        |
|         | Phaser 3121        |
|         | Phaser 3130        |
|         | Phaser 3420        |
|         | Phaser 3425        |
|         | Phaser 5500        |
|         | Phaser 3150        |
|         | Phaser 3160        |
|         | Phaser 3117        |
|         | Phaser 3122        |
|         | Phaser 3124        |
|         | Phaser 3140        |
|         | Phaser 3155        |
|         | Phaser 3020        |
|         | Phaser 3052        |
|         | Phaser 3260        |
|         | WorkCentre 3025    |
|         | WorkCentre 3215    |
|         | WorkCentre 3225    |
|         | Phaser 6100        |
|         | Phaser 6110        |
| Dell    | 1100               |
|         | 1110               |
| HP      | Laser 10x          |
|         | Laser MFP 13x      |
|         | Laser 1003–1008    |
|         | Laser MFP 1136–1139 / 1188 |
|         | LaserJet MFP M433  |
|         | LaserJet MFP M436  |
| Toshiba | eSTUDIO180S        |
| Lexmark | X215 MFP           |

## Contributing

Preserve the protocol snapshots and run the test configurations in
[BUILDING.md](BUILDING.md). See the [architecture guide](docs/wiki_architecture.md)
for the IPP callbacks and shared compression code.

The driver was created by Aurélien Croc (aurelien at ap2c dot org) and contains many contributions from Till Kamppeter (till dot kamppeter at gmail dot com). The C++23 modernization and build-system rework for 3.0.0 were contributed by Michael Maertzdorf (dutch2005). See `AUTHORS` for the contributor list.

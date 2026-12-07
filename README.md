# lib_01_esp32_ota_update

Arduino library for signed firmware updates on ESP32. The application checks
the published version, can display release information, and decides when to
install the update. The library downloads the update over HTTPS and verifies
the ECDSA P-256 signature before selecting the next boot slot.

For a working "example application" using this library also see https://github.com/CharlyTheBrave/test_01_otademo

## Integration

The library requires Arduino-ESP32 3.3.x with ESP-IDF 5.5, a network connection,
and a partition table with `otadata`, `ota_0`, and `ota_1`. The application
binary must fit in each OTA slot. If bootloader rollback is enabled, the
application confirms the new boot after its self-test.
[Arduino-ESP32 releases](https://github.com/espressif/arduino-esp32/releases)
[ESP-IDF OTA](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32/api-reference/system/ota.html)

In a neighboring PlatformIO project, add the dependency to the existing
environment. Choose the board and partition scheme for your device.

```ini
[env:esp32dev]
platform = espressif32@8.0.0
board = esp32dev
framework = arduino
lib_deps =
    symlink://../lib_01_esp32_ota_update
```

You can also specify the repository's Git URL with a commit or tag in
`lib_deps`. For the Arduino IDE, copy the repository folder into the
sketchbook's `libraries` directory and open the
[SignedOta example](examples/SignedOta/SignedOta.ino). Follow the PlatformIO
key setup below, then run `pio run` to generate `ota_config.h` and copy it
into the sketch folder for the Arduino IDE build. Refresh that copy when
the version, URLs, or public key change.

Use `#include <ota_update.h>` in your project. OTA calls are synchronous and
should run from the same task.

1. Connect to the network and call `OtaUpdate::begin()`.
2. Call `quickCheck(versionUrl, installedVersion)` to read the published
   version. A return value of `0` means no newer version was found or the
   request failed.
3. Call `getReleaseDetails(firmwareUrl, installedVersion, publishedVersion, release)`
   to check the package header and fetch available metadata.
4. Once the update is approved, call
   `installUpdate(release, installedVersion, otaPublicKey)`.
   A return value greater than `0` means the next boot slot has been selected.
   The application restarts the device with `ESP.restart()`. An optional
   fourth argument `void (*progress)(size_t done, size_t total)` is called
   after every downloaded 2 KB block, for example to draw a progress bar.

After a failed call, `lastError()` returns a short English reason for display,
for example `version file: HTTP 404 (not found)`,
`firmware: release 5 does not match published 6` or
`firmware: signature rejected`. It is empty after a successful call and when
`quickCheck` found no newer version. `lastPublishedVersion()` returns the
version the last `quickCheck` read, also when it is not newer than the
installed one (0 if the file could not be read). The library also logs every
step on `Serial`.

## Preparing the signing key

The included PlatformIO project builds the SignedOta example and uses the same
`espsecure` V1 workflow as `test_01_otademo`. Set the Wi-Fi credentials in
the sketch and the two HTTPS URLs in `platformio.ini`. In your own PlatformIO
project, copy [scripts/ota_release.py](scripts/ota_release.py), create
`version.txt` with the initial decimal firmware version, and add these settings
to the environment alongside `lib_deps`. Add `keys/` to your project's
`.gitignore`.

```ini
extra_scripts = pre:scripts/ota_release.py
custom_ota_url = https://example.com/ota/firmware.bin
custom_ota_latest_version_url = https://example.com/ota/version-latest.txt
```

Run this command from the firmware project root.

```sh
pio run -t ota-key
```

The target creates `keys/ota-signing-key.pem` if needed and exports
`keys/ota-public-key.bin` as the 64-byte P-256 point `X || Y`. To keep using
an existing key from `test_01_otademo`, securely copy its
`ota-signing-key.pem` into the new project's `keys/` directory before running
the target. Keep that key for devices that already trust its public key.

Each build generates `.pio/build/<env>/ota_config.h` from the project
settings, `version.txt`, and the exported public key. Include this header in
the sketch. It provides `firmwareVersion`, `otaUrl`, `otaLatestVersionUrl`,
`hasOtaKey`, and `otaPublicKey`. The key passed to `installUpdate()` is the
65-byte uncompressed point `0x04 || X || Y`. The example enables OTA only
when the generated header contains a public key.

Keep the private key out of version control and release assets. Use separate
keys for device families with incompatible firmware.

## Publishing firmware

Build and flash the initial firmware over USB after running `ota-key`. For
each update, increment `version.txt` and run the release target.

```sh
pio run -t ota-release
```

The target uses `espsecure` (from the `tool-esptool` package, or with the
pioarduino platform `python -m espsecure` of the PlatformIO environment) to
sign the OTA package and verify its signature
against the exported public key. The signed package and build metadata are
written to `.pio/build/<env>/ota/firmware.bin` and
`.pio/build/<env>/ota/build-info.json`. The regular application binary for
USB flashing is at `.pio/build/<env>/firmware.bin`.

1. Publish the signed `firmware.bin` and `build-info.json` over HTTPS. The
   server must provide the full firmware package size in `Content-Length`.
2. Once the assets are available, set `version-latest.txt` to the released
   decimal version and publish it at the configured version URL. This step
   controls when devices are offered the update.

For public GitHub releases, you can use
`https://github.com/<owner>/<repo>/releases/latest/download/firmware.bin`
as the firmware URL. The library fetches the tag, title, and release notes
(the first `OtaUpdate::releaseNotesMaxCharacters` = 512 characters) when
available. An optional `build-info.json` asset supplies the `built_at`
field when its numeric `firmware_version` matches the package header.

The package contains `OTA1`, a little-endian `uint32` version, the application
binary, and a 68-byte trailer in espsecure V1 format. The signature covers
the header and the entire application binary. The library verifies it during
installation before selecting the next boot slot.

#pragma once

#include <WString.h>
#include <stddef.h>
#include <stdint.h>

namespace OtaUpdate {

constexpr int httpTxBuffer = 4096;

// ReleaseDetails::notes keeps at most this many (UTF-8) characters of the release description.
constexpr size_t releaseNotesMaxCharacters = 512;

// Called by installUpdate after each downloaded block: bytes of the application image written so
// far and its total size. Runs in the caller's task; keep it short.
using ProgressCallback = void (*)(size_t done, size_t total);

// Initialize the cryptography backend. installUpdate also initializes it.
bool begin();

struct ReleaseDetails {
    uint32_t version = 0;
    String assetUrl;
    String tag;
    String title;
    String builtAt;
    String notes;
};

// Read only the published version file. Return a newer version, or 0 otherwise.
uint32_t quickCheck(const char *latestVersionUrl, uint32_t installedVersion);

// Read the asset header and fetch available metadata without writing to flash.
bool getReleaseDetails(const char *firmwareUrl, uint32_t installedVersion,
                       uint32_t publishedVersion, ReleaseDetails &details);

// Reopen the previewed asset, validate its version and signature, and select it
// for the next boot. Return the selected version on success, or 0 otherwise.
// The caller is responsible for restarting the device.
// The public key is an uncompressed P-256 point (0x04, then 32 bytes each for X and Y).
uint32_t installUpdate(const ReleaseDetails &details, uint32_t installedVersion,
                       const uint8_t (&publicKey)[65], ProgressCallback progress = nullptr);

// Short English description of why the last quickCheck, getReleaseDetails or installUpdate call
// failed, for example "firmware.bin: HTTP 404". Empty after a successful call and when quickCheck
// found no newer version.
const char *lastError();

// The version read from the version file by the last quickCheck call, even if it is not newer than
// the installed version. 0 if the file could not be read.
uint32_t lastPublishedVersion();

} // namespace OtaUpdate

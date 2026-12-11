// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "sync_bundle.h"

#include <openssl/crypto.h>

#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxSyncFieldBytes = 4096;

struct ScopedStringCleanse {
  std::string* target = nullptr;

  explicit ScopedStringCleanse(std::string* t) : target(t) {}

  ~ScopedStringCleanse() {
    if (target != nullptr && !target->empty()) {
      OPENSSL_cleanse(target->data(), target->size());
    }
  }

  ScopedStringCleanse(const ScopedStringCleanse&) = delete;
  ScopedStringCleanse& operator=(const ScopedStringCleanse&) = delete;
};

struct ParsedProfile {
  std::string name;
  std::string anchor_id;
  std::string engine_flavor;
};

bool HasControlChars(std::string_view value) {
  for (char c : value) {
    const auto uc = static_cast<unsigned char>(c);
    if (uc < 0x20 || uc == 0x7f) {
      return true;
    }
  }
  return false;
}

bool IsAllWhitespace(std::string_view value) {
  for (char c : value) {
    if (c != ' ' && c != '\t' && c != '\r' && c != '\n' && c != '\v' &&
        c != '\f') {
      return false;
    }
  }
  return true;
}

bool IsValidHex(std::string_view hex) {
  for (char c : hex) {
    const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                    (c >= 'A' && c <= 'F');
    if (!ok) {
      return false;
    }
  }
  return true;
}

bool IsSafeImportedProfileId(std::string_view id) {
  if (id.empty() || id.size() > kMaxSyncFieldBytes || id == "." ||
      IsAllWhitespace(id)) {
    return false;
  }
  if (id.find("..") != std::string_view::npos) {
    return false;
  }
  for (char c : id) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '/' || c == '\\' || uc < 0x20 || uc == 0x7f) {
      return false;
    }
  }
  return true;
}

bool IsSafeImportedProfileName(std::string_view name) {
  if (name.empty() || name.size() > kMaxSyncFieldBytes || name == "." ||
      IsAllWhitespace(name)) {
    return false;
  }
  if (name.find("..") != std::string_view::npos) {
    return false;
  }
  for (char c : name) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '/' || c == '\\' || uc < 0x20 || uc == 0x7f) {
      return false;
    }
  }
  return true;
}

std::string SanitizeBundleField(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (char c : input) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '|' || uc < 0x20 || uc == 0x7f) {
      out.push_back(' ');
    } else {
      out.push_back(c);
    }
  }
  return out;
}

std::string NormalizeEngineFlavor(std::string_view flavor) {
  return (flavor == "gecko") ? "gecko" : "chromium";
}

}  // namespace

SyncExportResult ExportEncryptedProfiles(const ProfileStore& store,
                                         const std::string& passphrase) {
  try {
    if (passphrase.empty()) {
      return SyncExportResult{false, "passphrase must not be empty", {}, 0};
    }
    if (passphrase.size() > kMaxVaultPassphraseBytes) {
      return SyncExportResult{false, "passphrase exceeds maximum length", {}, 0};
    }

    const std::vector<ProfileRecord> active_profiles = store.ListProfiles();
    if (active_profiles.size() > kMaxSyncBundleProfiles) {
      return SyncExportResult{
          false, "profile count exceeds sync bundle limit", {}, 0};
    }

    std::string payload;
    ScopedStringCleanse payload_guard(&payload);
    for (const auto& profile : active_profiles) {
      const std::string name = SanitizeBundleField(profile.name);
      const std::string anchor_id = SanitizeBundleField(profile.anchor_id);
      const std::string engine_flavor =
          NormalizeEngineFlavor(profile.engine_flavor);

      if (name.size() > kMaxSyncFieldBytes ||
          anchor_id.size() > kMaxSyncFieldBytes) {
        return SyncExportResult{
            false, "profile field exceeds maximum length", {}, 0};
      }

      const std::size_t record_bytes =
          name.size() + 1 + anchor_id.size() + 1 + engine_flavor.size() + 1;
      if (record_bytes > kMaxSyncBundlePayloadBytes ||
          payload.size() > kMaxSyncBundlePayloadBytes - record_bytes) {
        return SyncExportResult{
            false, "profile bundle payload exceeds 64 MiB limit", {}, 0};
      }

      payload.append(name);
      payload.push_back('|');
      payload.append(anchor_id);
      payload.push_back('|');
      payload.append(engine_flavor);
      payload.push_back('\n');
    }

    auto encrypted = EncryptAes256Gcm(payload, passphrase);
    if (!encrypted.has_value()) {
      return SyncExportResult{false, "failed to encrypt profile bundle", {}, 0};
    }

    return SyncExportResult{true, "", std::move(*encrypted),
                            active_profiles.size()};
  } catch (...) {
    return SyncExportResult{false, "failed to export profile bundle", {}, 0};
  }
}

SyncImportResult ImportEncryptedProfiles(ProfileStore& store,
                                         const EncryptedEnvelope& env,
                                         const std::string& passphrase) {
  try {
    if (passphrase.empty()) {
      return SyncImportResult{false, "passphrase must not be empty", 0};
    }
    if (passphrase.size() > kMaxVaultPassphraseBytes) {
      return SyncImportResult{false, "passphrase exceeds maximum length", 0};
    }

    if (env.salt_hex.empty() || env.iv_hex.empty() || env.tag_hex.empty()) {
      return SyncImportResult{false, "sync bundle envelope must not be empty", 0};
    }

    if (env.salt_hex.size() != kAes256GcmSaltBytes * 2 ||
        env.iv_hex.size() != kAes256GcmIvBytes * 2 ||
        env.tag_hex.size() != kAes256GcmTagBytes * 2) {
      return SyncImportResult{
          false, "invalid sync bundle envelope metadata length", 0};
    }

    if (env.ciphertext_hex.size() > kMaxSyncBundleCiphertextHexBytes) {
      return SyncImportResult{
          false, "sync bundle payload exceeds 64 MiB limit", 0};
    }

    if ((env.ciphertext_hex.size() % 2) != 0) {
      return SyncImportResult{
          false, "malformed ciphertext hex length in sync bundle", 0};
    }

    if (!IsValidHex(env.salt_hex) || !IsValidHex(env.iv_hex) ||
        !IsValidHex(env.tag_hex) || !IsValidHex(env.ciphertext_hex)) {
      return SyncImportResult{
          false, "invalid hex encoding in sync bundle envelope", 0};
    }

    auto decrypted = DecryptAes256Gcm(env, passphrase);
    if (!decrypted.has_value()) {
      return SyncImportResult{
          false, "decryption failed: invalid passphrase or tampered envelope", 0};
    }
    ScopedStringCleanse decrypted_guard(&(*decrypted));

    if (decrypted->size() > kMaxSyncBundlePayloadBytes) {
      return SyncImportResult{
          false, "decrypted sync bundle payload exceeds 64 MiB limit", 0};
    }

    std::vector<ParsedProfile> parsed;
    std::istringstream stream(*decrypted);
    std::string line;
    while (std::getline(stream, line)) {
      if (!line.empty() && line.back() == '\r') {
        line.pop_back();
      }
      if (line.empty()) {
        continue;
      }
      if (HasControlChars(line)) {
        return SyncImportResult{
            false, "invalid control character in sync bundle record", 0};
      }

      if (parsed.size() >= kMaxSyncBundleProfiles) {
        return SyncImportResult{
            false, "sync bundle exceeds maximum profile count", 0};
      }

      const std::size_t sep1 = line.find('|');
      if (sep1 == std::string::npos) {
        return SyncImportResult{
            false, "malformed profile record in sync bundle", 0};
      }
      const std::size_t sep2 = line.find('|', sep1 + 1);
      if (sep2 == std::string::npos ||
          line.find('|', sep2 + 1) != std::string::npos) {
        return SyncImportResult{
            false, "malformed profile record in sync bundle", 0};
      }

      ParsedProfile entry;
      entry.name = line.substr(0, sep1);
      entry.anchor_id = line.substr(sep1 + 1, sep2 - sep1 - 1);
      entry.engine_flavor = line.substr(sep2 + 1);

      if (!IsSafeImportedProfileName(entry.name) ||
          !IsSafeImportedProfileId(entry.anchor_id) ||
          (entry.engine_flavor != "chromium" && entry.engine_flavor != "gecko")) {
        return SyncImportResult{false, "invalid profile fields in sync bundle",
                                0};
      }

      parsed.push_back(std::move(entry));
    }

    for (const auto& entry : parsed) {
      store.CreateProfile(entry.name, entry.anchor_id, entry.engine_flavor);
    }

    return SyncImportResult{true, "", parsed.size()};
  } catch (...) {
    return SyncImportResult{false, "failed to import profile bundle", 0};
  }
}

}  // namespace prismd

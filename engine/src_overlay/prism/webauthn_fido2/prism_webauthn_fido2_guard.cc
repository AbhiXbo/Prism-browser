// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v18.0.0 (Wave 15) — Module #33: Isolated Virtual WebAuthn / CTAP2 Authenticator Guard

#include "prism_webauthn_fido2_guard.h"

#include <algorithm>
#include <limits>

namespace prism::webauthn_fido2 {

namespace {

constexpr char kHexChars[] = "0123456789abcdef";
constexpr std::size_t kMaxProfileIdBytes = 128U;
constexpr std::size_t kMaxRpIdBytes = 255U;
constexpr std::size_t kMaxTokenFieldBytes = 512U;
constexpr std::size_t kMaxStoredCredentials = 16384U;

[[nodiscard]] bool IsValidTokenField(std::string_view value) noexcept {
  if (value.size() > kMaxTokenFieldBytes) {
    return false;
  }
  for (char c : value) {
    const auto uc = static_cast<unsigned char>(c);
    if (uc < 0x20U || uc >= 0x7FU || c == '|') {
      return false;
    }
  }
  return true;
}

std::string LowerAscii(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    if (c >= 'A' && c <= 'Z') {
      out.push_back(static_cast<char>(c - 'A' + 'a'));
    } else {
      out.push_back(c);
    }
  }
  return out;
}

}  // namespace

WebAuthnFido2Guard::WebAuthnFido2Guard(std::uint64_t device_seed) noexcept
    : device_seed_(device_seed) {}

std::uint64_t WebAuthnFido2Guard::Fnv1a64(std::string_view data,
                                          std::uint64_t seed) noexcept {
  std::uint64_t h = 0xCBF29CE484222325ULL ^ seed;
  for (char raw : data) {
    h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(raw));
    h *= 0x100000001B3ULL;
  }
  return h;
}

std::string WebAuthnFido2Guard::ToHex64(std::uint64_t v) {
  std::string out(16, '0');
  for (int i = 15; i >= 0; --i) {
    out[static_cast<std::size_t>(i)] = kHexChars[v & 0xFU];
    v >>= 4U;
  }
  return out;
}

bool WebAuthnFido2Guard::IsValidScope(std::string_view profile_id,
                                      std::string_view rp_id) noexcept {
  if (profile_id.empty() || profile_id.size() > kMaxProfileIdBytes ||
      rp_id.empty() || rp_id.size() > kMaxRpIdBytes) {
    return false;
  }
  for (char c : profile_id) {
    const auto uc = static_cast<unsigned char>(c);
    if (uc <= 0x20U || uc >= 0x7FU || c == '|') {
      return false;
    }
  }
  if (rp_id.front() == '.' || rp_id.back() == '.') {
    return false;
  }
  for (char c : rp_id) {
    const auto uc = static_cast<unsigned char>(c);
    if (uc <= 0x20U || uc >= 0x7FU || c == '/' || c == '\\' || c == ':' ||
        c == '|' || c == '?' || c == '#' || c == '@') {
      return false;
    }
  }
  return true;
}

std::array<std::uint8_t, 16> WebAuthnFido2Guard::DeriveProfileAaguid(
    std::string_view profile_id) const noexcept {
  // Privacy-preserving zeroed/masked AAGUID (standard "none" attestation behavior)
  // mixed deterministically only if needed; here we keep RFC-style masked UUIDv4 layout.
  const std::uint64_t hi = Fnv1a64(profile_id, device_seed_ ^ 0xA1A2A3A4ULL);
  const std::uint64_t lo = Fnv1a64(profile_id, device_seed_ ^ 0xB1B2B3B4ULL);
  std::array<std::uint8_t, 16> out{};
  for (std::size_t i = 0; i < 8; ++i) {
    out[i] = static_cast<std::uint8_t>((hi >> (56U - i * 8U)) & 0xFFU);
    out[8 + i] = static_cast<std::uint8_t>((lo >> (56U - i * 8U)) & 0xFFU);
  }
  out[6] = static_cast<std::uint8_t>((out[6] & 0x0FU) | 0x40U);
  out[8] = static_cast<std::uint8_t>((out[8] & 0x3FU) | 0x80U);
  return out;
}

MakeCredentialResult WebAuthnFido2Guard::MakeCredential(
    const MakeCredentialRequest& req) {
  MakeCredentialResult res;
  if (!IsValidScope(req.profile_id, req.rp_id) || req.user_handle_hex.empty() ||
      !IsValidTokenField(req.user_handle_hex) ||
      !IsValidTokenField(req.client_data_hash_hex)) {
    res.status = CtapStatus::kDeniedInvalidScope;
    return res;
  }
  if (!req.user_present) {
    res.status = CtapStatus::kDeniedUserPresenceRequired;
    return res;
  }
  if (req.uv_policy == UserVerificationPolicy::kRequired && !req.user_verified) {
    res.status = CtapStatus::kDeniedUserVerificationRequired;
    return res;
  }

  if (store_.size() >= kMaxStoredCredentials ||
      creation_nonce_ == std::numeric_limits<std::uint64_t>::max()) {
    res.status = CtapStatus::kDeniedInvalidScope;
    return res;
  }

  const std::string rp_norm = LowerAscii(req.rp_id);
  const std::uint64_t nonce = creation_nonce_++;
  const std::string material = req.profile_id + "|" + rp_norm + "|" +
                               req.user_handle_hex + "|" + std::to_string(nonce);
  const std::uint64_t h1 = Fnv1a64(material, device_seed_);
  const std::uint64_t h2 = Fnv1a64(material, device_seed_ ^ 0x9E3779B97F4A7C15ULL);
  const std::string cred_id = ToHex64(h1) + ToHex64(h2);

  for (const auto& existing : store_) {
    if (existing.credential_id_hex == cred_id) {
      res.status = CtapStatus::kDeniedDuplicateCredential;
      return res;
    }
  }

  VirtualCredentialRecord rec;
  rec.profile_id = req.profile_id;
  rec.rp_id = rp_norm;
  rec.credential_id_hex = cred_id;
  rec.user_handle_hex = req.user_handle_hex;
  rec.sign_count = 1;
  rec.key_material_tag = h1 ^ h2;
  rec.resident_key = (req.rk_policy != ResidentKeyPolicy::kDiscouraged);
  store_.push_back(rec);

  res.status = CtapStatus::kOk;
  res.credential_id_hex = cred_id;
  res.attestation_format = "none";
  res.aaguid = DeriveProfileAaguid(req.profile_id);
  res.sign_count = rec.sign_count;
  return res;
}

GetAssertionResult WebAuthnFido2Guard::GetAssertion(
    const GetAssertionRequest& req) {
  GetAssertionResult res;
  if (!IsValidScope(req.profile_id, req.rp_id) ||
      !IsValidTokenField(req.credential_id_hex) ||
      !IsValidTokenField(req.client_data_hash_hex)) {
    res.status = CtapStatus::kDeniedInvalidScope;
    return res;
  }
  if (!req.user_present) {
    res.status = CtapStatus::kDeniedUserPresenceRequired;
    return res;
  }
  if (req.uv_policy == UserVerificationPolicy::kRequired && !req.user_verified) {
    res.status = CtapStatus::kDeniedUserVerificationRequired;
    return res;
  }

  const std::string rp_norm = LowerAscii(req.rp_id);
  VirtualCredentialRecord* matched = nullptr;
  bool seen_cross_profile = false;
  bool seen_cross_rp = false;

  for (auto& rec : store_) {
    const bool id_matches =
        req.credential_id_hex.empty()
            ? rec.resident_key
            : (rec.credential_id_hex == req.credential_id_hex);
    if (!id_matches) {
      continue;
    }
    if (rec.profile_id == req.profile_id && rec.rp_id == rp_norm) {
      matched = &rec;
      break;
    }
    if (rec.profile_id != req.profile_id && rec.rp_id == rp_norm) {
      seen_cross_profile = true;
    } else if (rec.profile_id == req.profile_id && rec.rp_id != rp_norm) {
      seen_cross_rp = true;
    }
  }

  if (matched == nullptr) {
    if (seen_cross_profile) {
      res.status = CtapStatus::kDeniedCrossProfile;
    } else if (seen_cross_rp) {
      res.status = CtapStatus::kDeniedCrossRpId;
    } else {
      res.status = CtapStatus::kDeniedNotFound;
    }
    return res;
  }

  if (matched->sign_count < std::numeric_limits<std::uint32_t>::max()) {
    matched->sign_count += 1U;
  }
  const std::string sig_input = matched->credential_id_hex + "|" + rp_norm + "|" +
                                req.client_data_hash_hex + "|" +
                                std::to_string(matched->sign_count);
  const std::uint64_t s1 = Fnv1a64(sig_input, matched->key_material_tag);
  const std::uint64_t s2 = Fnv1a64(sig_input, matched->key_material_tag ^ 0xD1B54A32D192ED03ULL);

  res.status = CtapStatus::kOk;
  res.credential_id_hex = matched->credential_id_hex;
  res.signature_hex = ToHex64(s1) + ToHex64(s2);
  res.sign_count = matched->sign_count;
  res.flags = static_cast<std::uint8_t>((req.user_present ? 0x01U : 0x00U) |
                                        (req.user_verified ? 0x04U : 0x00U));
  return res;
}

std::size_t WebAuthnFido2Guard::CountCredentialsForProfile(
    std::string_view profile_id) const noexcept {
  std::size_t n = 0;
  for (const auto& rec : store_) {
    if (rec.profile_id == profile_id) {
      ++n;
    }
  }
  return n;
}

std::size_t WebAuthnFido2Guard::PurgeProfile(std::string_view profile_id) noexcept {
  if (profile_id.empty()) {
    return 0U;
  }
  const std::size_t before = store_.size();
  store_.erase(
      std::remove_if(store_.begin(), store_.end(),
                     [profile_id](VirtualCredentialRecord& r) {
                       if (r.profile_id == profile_id) {
                         r.key_material_tag = 0ULL;
                         return true;
                       }
                       return false;
                     }),
      store_.end());
  return before - store_.size();
}

}  // namespace prism::webauthn_fido2

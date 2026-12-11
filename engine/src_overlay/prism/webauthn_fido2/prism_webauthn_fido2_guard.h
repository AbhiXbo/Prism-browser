// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v18.0.0 (Wave 15) — Module #33: Isolated Virtual WebAuthn / CTAP2 Authenticator Guard
// Copyright (c) 2026 Prism Browser Project. MIT/Apache-2.0 clean-room C++20.

#ifndef PRISM_WEBAUTHN_FIDO2_PRISM_WEBAUTHN_FIDO2_GUARD_H_
#define PRISM_WEBAUTHN_FIDO2_PRISM_WEBAUTHN_FIDO2_GUARD_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace prism::webauthn_fido2 {

enum class ResidentKeyPolicy : std::uint8_t {
  kDiscouraged = 0,
  kPreferred = 1,
  kRequired = 2,
};

enum class UserVerificationPolicy : std::uint8_t {
  kDiscouraged = 0,
  kPreferred = 1,
  kRequired = 2,
};

enum class CtapStatus : std::uint8_t {
  kOk = 0,
  kDeniedInvalidScope,
  kDeniedUserPresenceRequired,
  kDeniedUserVerificationRequired,
  kDeniedCrossProfile,
  kDeniedCrossRpId,
  kDeniedNotFound,
  kDeniedDuplicateCredential,
};

struct VirtualCredentialRecord {
  std::string profile_id;
  std::string rp_id;
  std::string credential_id_hex;
  std::string user_handle_hex;
  std::uint32_t sign_count = 0;
  std::uint64_t key_material_tag = 0;
  bool resident_key = false;
};

struct MakeCredentialRequest {
  std::string profile_id;
  std::string rp_id;
  std::string user_handle_hex;
  std::string client_data_hash_hex;
  bool user_present = false;
  bool user_verified = false;
  UserVerificationPolicy uv_policy = UserVerificationPolicy::kPreferred;
  ResidentKeyPolicy rk_policy = ResidentKeyPolicy::kPreferred;
};

struct MakeCredentialResult {
  CtapStatus status = CtapStatus::kDeniedInvalidScope;
  std::string credential_id_hex;
  std::string attestation_format;  // Always "none" for privacy-preserving anti-detect
  std::array<std::uint8_t, 16> aaguid{};
  std::uint32_t sign_count = 0;

  [[nodiscard]] bool Ok() const noexcept { return status == CtapStatus::kOk; }
};

struct GetAssertionRequest {
  std::string profile_id;
  std::string rp_id;
  std::string credential_id_hex;  // Optional: if empty, matches first resident cred for (profile, rp_id)
  std::string client_data_hash_hex;
  bool user_present = false;
  bool user_verified = false;
  UserVerificationPolicy uv_policy = UserVerificationPolicy::kPreferred;
};

struct GetAssertionResult {
  CtapStatus status = CtapStatus::kDeniedNotFound;
  std::string credential_id_hex;
  std::string signature_hex;
  std::uint32_t sign_count = 0;
  std::uint8_t flags = 0;  // bit 0: UP, bit 2: UV

  [[nodiscard]] bool Ok() const noexcept { return status == CtapStatus::kOk; }
};

class WebAuthnFido2Guard {
 public:
  explicit WebAuthnFido2Guard(std::uint64_t device_seed = 0x505249534D3138ULL) noexcept;

  [[nodiscard]] std::array<std::uint8_t, 16> DeriveProfileAaguid(
      std::string_view profile_id) const noexcept;

  [[nodiscard]] MakeCredentialResult MakeCredential(const MakeCredentialRequest& req);
  [[nodiscard]] GetAssertionResult GetAssertion(const GetAssertionRequest& req);

  [[nodiscard]] std::size_t CountCredentialsForProfile(std::string_view profile_id) const noexcept;
  std::size_t PurgeProfile(std::string_view profile_id) noexcept;

 private:
  [[nodiscard]] static std::uint64_t Fnv1a64(std::string_view data, std::uint64_t seed) noexcept;
  [[nodiscard]] static std::string ToHex64(std::uint64_t v);
  [[nodiscard]] static bool IsValidScope(std::string_view profile_id, std::string_view rp_id) noexcept;

  std::uint64_t device_seed_;
  std::uint64_t creation_nonce_ = 1;
  std::vector<VirtualCredentialRecord> store_;
};

}  // namespace prism::webauthn_fido2

#endif  // PRISM_WEBAUTHN_FIDO2_PRISM_WEBAUTHN_FIDO2_GUARD_H_

// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v17.0.0 (Wave 14)
// Profile-Isolated Credential & Autofill Boundary Enforcement
// Copyright (c) 2026 Prism Browser Project.
// Standalone, zero-dependency C++20 header.

#ifndef PRISM_AUTOFILL_VAULT_PRISM_AUTOFILL_ISOLATION_H_
#define PRISM_AUTOFILL_VAULT_PRISM_AUTOFILL_ISOLATION_H_

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#if defined(_WIN32) && defined(SecureZeroMemory)
#undef SecureZeroMemory
#endif

namespace prism::autofill_vault {

void SecureZeroMemory(void* ptr, std::size_t size) noexcept;

[[nodiscard]] bool ConstantTimeEquals(std::string_view lhs,
                                      std::string_view rhs) noexcept;

class SecureString {
 public:
  SecureString() noexcept = default;
  explicit SecureString(std::string_view value);
  ~SecureString() noexcept;

  SecureString(const SecureString&) = delete;
  SecureString& operator=(const SecureString&) = delete;

  SecureString(SecureString&& other) noexcept;
  SecureString& operator=(SecureString&& other) noexcept;

  void Assign(std::string_view value);
  void Clear() noexcept;

  [[nodiscard]] std::string_view View() const noexcept;
  [[nodiscard]] std::size_t Size() const noexcept;
  [[nodiscard]] bool Empty() const noexcept;

 private:
  std::vector<char> buffer_;
};

struct OriginScope {
  std::string profile_id;
  std::string origin_scheme;
  std::string origin_host;
  std::uint16_t origin_port = 0;

  [[nodiscard]] bool IsValid() const noexcept;
  [[nodiscard]] OriginScope Canonicalized() const;
  [[nodiscard]] std::string ToCanonicalOrigin() const;

  [[nodiscard]] bool SameProfile(const OriginScope& other) const noexcept;
  [[nodiscard]] bool SameOrigin(const OriginScope& other) const noexcept;
  [[nodiscard]] bool ExactMatch(const OriginScope& other) const noexcept;
};

[[nodiscard]] std::uint16_t DefaultPortForScheme(
    std::string_view scheme) noexcept;

[[nodiscard]] bool IsTrustworthyOrigin(const OriginScope& scope) noexcept;

enum class FieldKind : std::uint8_t {
  kUnknown = 0,
  kUsername,
  kPassword,
  kOtp,
  kEmail,
};

struct FormFieldDescriptor {
  std::string field_name;
  std::string autocomplete_attr;
  std::string input_type;
  FieldKind declared_kind = FieldKind::kUnknown;
  bool is_visible = true;
  bool is_enabled = true;
  bool is_readonly = false;
  bool is_cross_origin_subframe = false;
};

[[nodiscard]] FieldKind ClassifyFormField(
    const FormFieldDescriptor& field) noexcept;

[[nodiscard]] bool IsSensitiveField(FieldKind kind) noexcept;

struct IsolationPolicy {
  bool require_gesture_for_identifiers = false;
  bool allow_insecure_http_for_identifiers = true;
  std::size_t max_audit_entries = 1024;
};

enum class FillStatus : std::uint8_t {
  kAllowed = 0,
  kDeniedInvalidScope,
  kDeniedCrossProfile,
  kDeniedCrossOrigin,
  kDeniedInsecureOrigin,
  kDeniedUnsupportedField,
  kDeniedFieldNotFillable,
  kDeniedMissingUserGesture,
  kDeniedNoMatchingCredential,
  kDeniedEmptyFieldValue,
};

enum class AuditEventType : std::uint8_t {
  kCredentialStored = 0,
  kCredentialRemoved,
  kProfilePurged,
  kFillAllowed,
  kFillDenied,
};

struct AuditRecord {
  std::uint64_t sequence_id = 0;
  std::uint64_t request_id = 0;
  std::int64_t timestamp_ms = 0;
  AuditEventType event_type = AuditEventType::kFillDenied;
  FillStatus status = FillStatus::kDeniedNoMatchingCredential;
  FieldKind field_kind = FieldKind::kUnknown;
  std::string profile_id;
  std::string canonical_origin;
  std::string record_id;
  bool had_user_gesture = false;
  std::string reason_code;
};

[[nodiscard]] std::string FormatAuditRecord(const AuditRecord& record);
[[nodiscard]] const char* FieldKindToString(FieldKind kind) noexcept;
[[nodiscard]] const char* FillStatusToString(FillStatus status) noexcept;
[[nodiscard]] const char* AuditEventTypeToString(AuditEventType type) noexcept;

struct CredentialEntry {
  std::string record_id;
  OriginScope scope;
  SecureString username;
  SecureString email;
  SecureString password;
  SecureString otp;
};

struct FillRequest {
  std::uint64_t request_id = 0;
  OriginScope target_scope;
  FormFieldDescriptor field;
  bool has_explicit_user_gesture = false;
  std::uint64_t user_gesture_token = 0;
  std::string preferred_record_id;
  std::int64_t timestamp_ms = 0;
};

struct FillResult {
  FillStatus status = FillStatus::kDeniedNoMatchingCredential;
  FieldKind matched_field = FieldKind::kUnknown;
  std::string matched_record_id;
  SecureString value;

  [[nodiscard]] bool Allowed() const noexcept {
    return status == FillStatus::kAllowed;
  }
};

class AutofillIsolationVault {
 public:
  explicit AutofillIsolationVault(IsolationPolicy policy = {});
  ~AutofillIsolationVault() noexcept;

  AutofillIsolationVault(const AutofillIsolationVault&) = delete;
  AutofillIsolationVault& operator=(const AutofillIsolationVault&) = delete;
  AutofillIsolationVault(AutofillIsolationVault&&) = delete;
  AutofillIsolationVault& operator=(AutofillIsolationVault&&) = delete;

  [[nodiscard]] bool StoreCredential(CredentialEntry entry,
                                     std::int64_t timestamp_ms = 0);
  [[nodiscard]] bool RemoveCredential(std::string_view profile_id,
                                      std::string_view record_id,
                                      std::int64_t timestamp_ms = 0);
  std::size_t PurgeProfile(std::string_view profile_id,
                           std::int64_t timestamp_ms = 0);
  void PurgeAll() noexcept;

  [[nodiscard]] FillResult RequestAutofill(const FillRequest& request);
  [[nodiscard]] std::vector<AuditRecord> GetAuditLog() const;
  void ClearAuditLog();
  [[nodiscard]] std::size_t CountForProfile(std::string_view profile_id) const;

 private:
  void AppendAuditLocked(std::uint64_t request_id,
                         std::int64_t timestamp_ms,
                         AuditEventType event_type,
                         FillStatus status,
                         FieldKind field_kind,
                         std::string_view profile_id,
                         std::string_view canonical_origin,
                         std::string_view record_id,
                         bool had_user_gesture);

  IsolationPolicy policy_;
  mutable std::mutex mutex_;
  std::vector<CredentialEntry> entries_;
  std::vector<AuditRecord> audit_log_;
  std::uint64_t next_sequence_id_ = 1;
};

}  // namespace prism::autofill_vault

#endif  // PRISM_AUTOFILL_VAULT_PRISM_AUTOFILL_ISOLATION_H_

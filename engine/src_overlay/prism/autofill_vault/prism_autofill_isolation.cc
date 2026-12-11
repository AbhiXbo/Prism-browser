// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v17.0.0 (Wave 14)
// Profile-Isolated Credential & Autofill Boundary Enforcement
// Copyright (c) 2026 Prism Browser Project.
// Standalone, zero-dependency C++20 implementation.

#include "prism_autofill_isolation.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <utility>

namespace prism::autofill_vault {

namespace {

[[nodiscard]] char ToLowerAscii(char ch) noexcept {
  if (ch >= 'A' && ch <= 'Z') {
    return static_cast<char>(ch - 'A' + 'a');
  }
  return ch;
}

[[nodiscard]] std::string ToLowerString(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (char ch : input) {
    out.push_back(ToLowerAscii(ch));
  }
  return out;
}

[[nodiscard]] bool IsAsciiAlpha(char ch) noexcept {
  return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

[[nodiscard]] bool IsAsciiDigit(char ch) noexcept {
  return ch >= '0' && ch <= '9';
}

[[nodiscard]] bool IsSafeIdentifierChar(char ch) noexcept {
  const auto uc = static_cast<unsigned char>(ch);
  return uc > 0x20U && uc < 0x7FU && ch != '|' && ch != '=';
}

[[nodiscard]] bool IsValidProfileId(std::string_view profile_id) noexcept {
  if (profile_id.empty() || profile_id.size() > 128U) {
    return false;
  }
  for (char ch : profile_id) {
    if (!IsSafeIdentifierChar(ch)) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] bool IsValidScheme(std::string_view scheme) noexcept {
  if (scheme.empty() || scheme.size() > 32U || !IsAsciiAlpha(scheme[0])) {
    return false;
  }
  for (char ch : scheme) {
    const bool ok = IsAsciiAlpha(ch) || IsAsciiDigit(ch) || ch == '+' ||
                    ch == '-' || ch == '.';
    if (!ok) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] bool IsValidHost(std::string_view host) noexcept {
  if (host.empty() || host.size() > 255U) {
    return false;
  }
  for (char ch : host) {
    const auto uc = static_cast<unsigned char>(ch);
    if (uc <= 0x20U || uc >= 0x7FU) {
      return false;
    }
    if (ch == '/' || ch == '\\' || ch == '@' || ch == '?' || ch == '#' ||
        ch == ' ') {
      return false;
    }
  }
  if (host == "[]") {
    return false;
  }
  return true;
}

constexpr std::size_t kMaxCredentialFieldBytes = 16384U;
constexpr std::size_t kMaxVaultEntries = 65536U;
constexpr std::size_t kMaxAuditEntriesCap = 65536U;
constexpr std::size_t kMaxAuditFieldBytes = 256U;
constexpr std::size_t kMaxFormFieldInspectBytes = 4096U;

[[nodiscard]] bool EqualsIgnoreCaseAscii(std::string_view lhs,
                                         std::string_view rhs) noexcept {
  if (lhs.size() != rhs.size()) {
    return false;
  }
  for (std::size_t i = 0U; i < lhs.size(); ++i) {
    if (ToLowerAscii(lhs[i]) != ToLowerAscii(rhs[i])) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] bool ContainsTokenIgnoreCaseAscii(
    std::string_view haystack, std::string_view needle_lower) noexcept {
  if (needle_lower.empty()) {
    return true;
  }
  const std::size_t limit = std::min(haystack.size(), kMaxFormFieldInspectBytes);
  if (limit < needle_lower.size()) {
    return false;
  }
  const std::size_t max_start = limit - needle_lower.size();
  for (std::size_t i = 0U; i <= max_start; ++i) {
    bool match = true;
    for (std::size_t j = 0U; j < needle_lower.size(); ++j) {
      if (ToLowerAscii(haystack[i + j]) != needle_lower[j]) {
        match = false;
        break;
      }
    }
    if (match) {
      return true;
    }
  }
  return false;
}

[[nodiscard]] bool IsLoopbackHostIgnoreCase(std::string_view host) noexcept {
  return EqualsIgnoreCaseAscii(host, "localhost") || host == "127.0.0.1" ||
         host == "[::1]" || host == "::1";
}

[[nodiscard]] std::int64_t ResolveTimestampMs(
    std::int64_t provided_ms) noexcept {
  if (provided_ms > 0) {
    return provided_ms;
  }
  const auto now = std::chrono::system_clock::now().time_since_epoch();
  return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
}

[[nodiscard]] std::string SanitizeForAudit(std::string_view text) {
  const std::string_view bounded =
      text.substr(0U, std::min(text.size(), kMaxAuditFieldBytes));
  std::string out;
  out.reserve(bounded.size());
  for (char ch : bounded) {
    const auto uc = static_cast<unsigned char>(ch);
    if (uc >= 0x20U && uc < 0x7FU && ch != '\n' && ch != '\r' && ch != '|') {
      out.push_back(ch);
    } else {
      out.push_back('_');
    }
  }
  return out;
}

[[nodiscard]] std::string_view ExtractFieldView(
    const CredentialEntry& entry, FieldKind kind) noexcept {
  switch (kind) {
    case FieldKind::kUsername:
      return entry.username.View();
    case FieldKind::kPassword:
      return entry.password.View();
    case FieldKind::kOtp:
      return entry.otp.View();
    case FieldKind::kEmail:
      return entry.email.View();
    case FieldKind::kUnknown:
      return {};
  }
  return {};
}

}  // namespace

void SecureZeroMemory(void* ptr, std::size_t size) noexcept {
  if (ptr == nullptr || size == 0U) {
    return;
  }
  volatile auto* bytes = static_cast<volatile std::uint8_t*>(ptr);
  for (std::size_t i = 0U; i < size; ++i) {
    bytes[i] = 0U;
  }
  std::atomic_signal_fence(std::memory_order_seq_cst);
}

bool ConstantTimeEquals(std::string_view lhs, std::string_view rhs) noexcept {
  const std::size_t max_len = std::max(lhs.size(), rhs.size());
  std::uint8_t diff = (lhs.size() == rhs.size()) ? 0U : 1U;
  for (std::size_t i = 0U; i < max_len; ++i) {
    const std::uint8_t a =
        (i < lhs.size()) ? static_cast<std::uint8_t>(lhs[i]) : 0U;
    const std::uint8_t b =
        (i < rhs.size()) ? static_cast<std::uint8_t>(rhs[i]) : 0U;
    diff = static_cast<std::uint8_t>(diff | static_cast<std::uint8_t>(a ^ b));
  }
  std::atomic_signal_fence(std::memory_order_seq_cst);
  return diff == 0U;
}

SecureString::SecureString(std::string_view value) { Assign(value); }

SecureString::~SecureString() noexcept { Clear(); }

SecureString::SecureString(SecureString&& other) noexcept
    : buffer_(std::move(other.buffer_)) {}

SecureString& SecureString::operator=(SecureString&& other) noexcept {
  if (this != &other) {
    Clear();
    buffer_ = std::move(other.buffer_);
  }
  return *this;
}

void SecureString::Assign(std::string_view value) {
  std::vector<char> next;
  if (!value.empty()) {
    next.assign(value.begin(), value.end());
  }
  Clear();
  buffer_ = std::move(next);
}

void SecureString::Clear() noexcept {
  if (!buffer_.empty()) {
    SecureZeroMemory(buffer_.data(), buffer_.size());
  }
  std::vector<char>().swap(buffer_);
}

std::string_view SecureString::View() const noexcept {
  if (buffer_.empty()) {
    return {};
  }
  return std::string_view(buffer_.data(), buffer_.size());
}

std::size_t SecureString::Size() const noexcept { return buffer_.size(); }

bool SecureString::Empty() const noexcept { return buffer_.empty(); }

std::uint16_t DefaultPortForScheme(std::string_view scheme) noexcept {
  if (EqualsIgnoreCaseAscii(scheme, "https")) {
    return 443U;
  }
  if (EqualsIgnoreCaseAscii(scheme, "http")) {
    return 80U;
  }
  return 0U;
}

bool OriginScope::IsValid() const noexcept {
  return IsValidProfileId(profile_id) && IsValidScheme(origin_scheme) &&
         IsValidHost(origin_host) && origin_port != 0U;
}

OriginScope OriginScope::Canonicalized() const {
  OriginScope canonical;
  canonical.profile_id = profile_id;
  canonical.origin_scheme = ToLowerString(origin_scheme);
  canonical.origin_host = ToLowerString(origin_host);
  canonical.origin_port = origin_port;
  return canonical;
}

std::string OriginScope::ToCanonicalOrigin() const {
  if (!IsValid()) {
    return "<invalid-origin>";
  }
  const OriginScope c = Canonicalized();
  return c.origin_scheme + "://" + c.origin_host + ":" +
         std::to_string(c.origin_port);
}

bool OriginScope::SameProfile(const OriginScope& other) const noexcept {
  return profile_id == other.profile_id;
}

bool OriginScope::SameOrigin(const OriginScope& other) const noexcept {
  if (origin_port != other.origin_port ||
      origin_scheme.size() != other.origin_scheme.size() ||
      origin_host.size() != other.origin_host.size()) {
    return false;
  }
  for (std::size_t i = 0U; i < origin_scheme.size(); ++i) {
    if (ToLowerAscii(origin_scheme[i]) !=
        ToLowerAscii(other.origin_scheme[i])) {
      return false;
    }
  }
  for (std::size_t i = 0U; i < origin_host.size(); ++i) {
    if (ToLowerAscii(origin_host[i]) != ToLowerAscii(other.origin_host[i])) {
      return false;
    }
  }
  return true;
}

bool OriginScope::ExactMatch(const OriginScope& other) const noexcept {
  return SameProfile(other) && SameOrigin(other);
}

bool IsTrustworthyOrigin(const OriginScope& scope) noexcept {
  if (!scope.IsValid()) {
    return false;
  }
  if (EqualsIgnoreCaseAscii(scope.origin_scheme, "https")) {
    return true;
  }
  if (EqualsIgnoreCaseAscii(scope.origin_scheme, "http") &&
      IsLoopbackHostIgnoreCase(scope.origin_host)) {
    return true;
  }
  return false;
}

FieldKind ClassifyFormField(const FormFieldDescriptor& field) noexcept {
  const std::string_view input_type = field.input_type;
  const std::string_view ac = field.autocomplete_attr;
  const std::string_view name = field.field_name;

  if (EqualsIgnoreCaseAscii(input_type, "password") ||
      EqualsIgnoreCaseAscii(ac, "current-password") ||
      EqualsIgnoreCaseAscii(ac, "new-password")) {
    return FieldKind::kPassword;
  }
  if (EqualsIgnoreCaseAscii(ac, "one-time-code")) {
    return FieldKind::kOtp;
  }
  if (field.declared_kind != FieldKind::kUnknown) {
    return field.declared_kind;
  }
  if (EqualsIgnoreCaseAscii(ac, "username")) {
    return FieldKind::kUsername;
  }
  if (EqualsIgnoreCaseAscii(ac, "email")) {
    return FieldKind::kEmail;
  }
  if (EqualsIgnoreCaseAscii(input_type, "email")) {
    return FieldKind::kEmail;
  }
  if (ContainsTokenIgnoreCaseAscii(name, "password") ||
      ContainsTokenIgnoreCaseAscii(name, "passwd") ||
      ContainsTokenIgnoreCaseAscii(name, "pwd")) {
    return FieldKind::kPassword;
  }
  if (ContainsTokenIgnoreCaseAscii(name, "otp") ||
      ContainsTokenIgnoreCaseAscii(name, "totp") ||
      ContainsTokenIgnoreCaseAscii(name, "2fa") ||
      ContainsTokenIgnoreCaseAscii(name, "mfa") ||
      ContainsTokenIgnoreCaseAscii(name, "one_time_code") ||
      ContainsTokenIgnoreCaseAscii(name, "verification_code")) {
    return FieldKind::kOtp;
  }
  if (ContainsTokenIgnoreCaseAscii(name, "email") ||
      ContainsTokenIgnoreCaseAscii(name, "e-mail")) {
    return FieldKind::kEmail;
  }
  if (ContainsTokenIgnoreCaseAscii(name, "username") ||
      ContainsTokenIgnoreCaseAscii(name, "user_name") ||
      ContainsTokenIgnoreCaseAscii(name, "login") ||
      ContainsTokenIgnoreCaseAscii(name, "userid")) {
    return FieldKind::kUsername;
  }
  return FieldKind::kUnknown;
}

bool IsSensitiveField(FieldKind kind) noexcept {
  return kind == FieldKind::kPassword || kind == FieldKind::kOtp;
}

const char* FieldKindToString(FieldKind kind) noexcept {
  switch (kind) {
    case FieldKind::kUnknown: return "unknown";
    case FieldKind::kUsername: return "username";
    case FieldKind::kPassword: return "password";
    case FieldKind::kOtp: return "otp";
    case FieldKind::kEmail: return "email";
  }
  return "unknown";
}

const char* FillStatusToString(FillStatus status) noexcept {
  switch (status) {
    case FillStatus::kAllowed: return "ALLOWED";
    case FillStatus::kDeniedInvalidScope: return "DENIED_INVALID_SCOPE";
    case FillStatus::kDeniedCrossProfile: return "DENIED_CROSS_PROFILE";
    case FillStatus::kDeniedCrossOrigin: return "DENIED_CROSS_ORIGIN";
    case FillStatus::kDeniedInsecureOrigin: return "DENIED_INSECURE_ORIGIN";
    case FillStatus::kDeniedUnsupportedField: return "DENIED_UNSUPPORTED_FIELD";
    case FillStatus::kDeniedFieldNotFillable: return "DENIED_FIELD_NOT_FILLABLE";
    case FillStatus::kDeniedMissingUserGesture: return "DENIED_MISSING_USER_GESTURE";
    case FillStatus::kDeniedNoMatchingCredential: return "DENIED_NO_MATCHING_CREDENTIAL";
    case FillStatus::kDeniedEmptyFieldValue: return "DENIED_EMPTY_FIELD_VALUE";
  }
  return "UNKNOWN";
}

const char* AuditEventTypeToString(AuditEventType type) noexcept {
  switch (type) {
    case AuditEventType::kCredentialStored: return "CREDENTIAL_STORED";
    case AuditEventType::kCredentialRemoved: return "CREDENTIAL_REMOVED";
    case AuditEventType::kProfilePurged: return "PROFILE_PURGED";
    case AuditEventType::kFillAllowed: return "FILL_ALLOWED";
    case AuditEventType::kFillDenied: return "FILL_DENIED";
  }
  return "UNKNOWN";
}

std::string FormatAuditRecord(const AuditRecord& record) {
  std::string out;
  out.reserve(192U);
  out += "seq=" + std::to_string(record.sequence_id);
  out += "|req=" + std::to_string(record.request_id);
  out += "|ts_ms=" + std::to_string(record.timestamp_ms);
  out += "|event=";
  out += AuditEventTypeToString(record.event_type);
  out += "|status=";
  out += FillStatusToString(record.status);
  out += "|field=";
  out += FieldKindToString(record.field_kind);
  out += "|profile=" + SanitizeForAudit(record.profile_id);
  out += "|origin=" + SanitizeForAudit(record.canonical_origin);
  out += "|record_id=" + SanitizeForAudit(record.record_id);
  out += "|gesture=";
  out += (record.had_user_gesture ? "1" : "0");
  out += "|reason=" + SanitizeForAudit(record.reason_code);
  return out;
}

AutofillIsolationVault::AutofillIsolationVault(IsolationPolicy policy)
    : policy_(policy) {
  if (policy_.max_audit_entries == 0U) {
    policy_.max_audit_entries = 1U;
  } else if (policy_.max_audit_entries > kMaxAuditEntriesCap) {
    policy_.max_audit_entries = kMaxAuditEntriesCap;
  }
}

AutofillIsolationVault::~AutofillIsolationVault() noexcept { PurgeAll(); }

bool AutofillIsolationVault::StoreCredential(CredentialEntry entry,
                                             std::int64_t timestamp_ms) {
  if (entry.record_id.empty() || !IsValidProfileId(entry.record_id) ||
      !entry.scope.IsValid()) {
    return false;
  }
  if (entry.username.Size() > kMaxCredentialFieldBytes ||
      entry.email.Size() > kMaxCredentialFieldBytes ||
      entry.password.Size() > kMaxCredentialFieldBytes ||
      entry.otp.Size() > kMaxCredentialFieldBytes) {
    return false;
  }

  entry.scope = entry.scope.Canonicalized();
  const std::int64_t ts = ResolveTimestampMs(timestamp_ms);

  std::lock_guard<std::mutex> lock(mutex_);

  for (auto& existing : entries_) {
    if (existing.record_id == entry.record_id) {
      if (!existing.scope.ExactMatch(entry.scope)) {
        return false;
      }
      const std::string profile = entry.scope.profile_id;
      const std::string origin = entry.scope.ToCanonicalOrigin();
      const std::string rec_id = entry.record_id;
      existing = std::move(entry);
      AppendAuditLocked(0U, ts, AuditEventType::kCredentialStored,
                        FillStatus::kAllowed, FieldKind::kUnknown, profile,
                        origin, rec_id, false);
      return true;
    }
  }

  if (entries_.size() >= kMaxVaultEntries) {
    return false;
  }
  const std::string profile = entry.scope.profile_id;
  const std::string origin = entry.scope.ToCanonicalOrigin();
  const std::string rec_id = entry.record_id;
  entries_.push_back(std::move(entry));

  AppendAuditLocked(0U, ts, AuditEventType::kCredentialStored,
                    FillStatus::kAllowed, FieldKind::kUnknown, profile, origin,
                    rec_id, false);
  return true;
}

bool AutofillIsolationVault::RemoveCredential(std::string_view profile_id,
                                              std::string_view record_id,
                                              std::int64_t timestamp_ms) {
  if (profile_id.empty() || record_id.empty()) {
    return false;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  for (auto it = entries_.begin(); it != entries_.end(); ++it) {
    if (it->record_id == record_id && it->scope.profile_id == profile_id) {
      const std::string origin = it->scope.ToCanonicalOrigin();
      it->username.Clear();
      it->email.Clear();
      it->password.Clear();
      it->otp.Clear();
      entries_.erase(it);

      AppendAuditLocked(0U, ResolveTimestampMs(timestamp_ms),
                        AuditEventType::kCredentialRemoved,
                        FillStatus::kAllowed, FieldKind::kUnknown, profile_id,
                        origin, record_id, false);
      return true;
    }
  }
  return false;
}

std::size_t AutofillIsolationVault::PurgeProfile(std::string_view profile_id,
                                                 std::int64_t timestamp_ms) {
  if (profile_id.empty()) {
    return 0U;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  std::size_t removed = 0U;
  auto it = entries_.begin();
  while (it != entries_.end()) {
    if (it->scope.profile_id == profile_id) {
      it->username.Clear();
      it->email.Clear();
      it->password.Clear();
      it->otp.Clear();
      it = entries_.erase(it);
      ++removed;
    } else {
      ++it;
    }
  }

  if (removed > 0U) {
    AppendAuditLocked(0U, ResolveTimestampMs(timestamp_ms),
                      AuditEventType::kProfilePurged, FillStatus::kAllowed,
                      FieldKind::kUnknown, profile_id, "<profile-scope>",
                      "<all>", false);
  }
  return removed;
}

void AutofillIsolationVault::PurgeAll() noexcept {
  std::lock_guard<std::mutex> lock(mutex_);
  for (auto& entry : entries_) {
    entry.username.Clear();
    entry.email.Clear();
    entry.password.Clear();
    entry.otp.Clear();
  }
  entries_.clear();
}

FillResult AutofillIsolationVault::RequestAutofill(const FillRequest& request) {
  FillResult result;
  const std::int64_t ts = ResolveTimestampMs(request.timestamp_ms);
  const FieldKind kind = ClassifyFormField(request.field);
  result.matched_field = kind;

  const bool valid_gesture =
      request.has_explicit_user_gesture && (request.user_gesture_token != 0U);

  std::lock_guard<std::mutex> lock(mutex_);

  if (!request.target_scope.IsValid()) {
    result.status = FillStatus::kDeniedInvalidScope;
    AppendAuditLocked(request.request_id, ts, AuditEventType::kFillDenied,
                      result.status, kind, request.target_scope.profile_id,
                      "<invalid-origin>", request.preferred_record_id,
                      valid_gesture);
    return result;
  }

  const OriginScope target = request.target_scope.Canonicalized();
  const std::string target_origin = target.ToCanonicalOrigin();

  if (kind == FieldKind::kUnknown) {
    result.status = FillStatus::kDeniedUnsupportedField;
    AppendAuditLocked(request.request_id, ts, AuditEventType::kFillDenied,
                      result.status, kind, target.profile_id, target_origin,
                      request.preferred_record_id, valid_gesture);
    return result;
  }

  if (!request.field.is_visible || !request.field.is_enabled ||
      request.field.is_readonly || request.field.is_cross_origin_subframe) {
    result.status = FillStatus::kDeniedFieldNotFillable;
    AppendAuditLocked(request.request_id, ts, AuditEventType::kFillDenied,
                      result.status, kind, target.profile_id, target_origin,
                      request.preferred_record_id, valid_gesture);
    return result;
  }

  const bool sensitive = IsSensitiveField(kind);
  if (sensitive || !policy_.allow_insecure_http_for_identifiers) {
    if (!IsTrustworthyOrigin(target)) {
      result.status = FillStatus::kDeniedInsecureOrigin;
      AppendAuditLocked(request.request_id, ts, AuditEventType::kFillDenied,
                        result.status, kind, target.profile_id, target_origin,
                        request.preferred_record_id, valid_gesture);
      return result;
    }
  }

  if ((sensitive || policy_.require_gesture_for_identifiers) && !valid_gesture) {
    result.status = FillStatus::kDeniedMissingUserGesture;
    AppendAuditLocked(request.request_id, ts, AuditEventType::kFillDenied,
                      result.status, kind, target.profile_id, target_origin,
                      request.preferred_record_id, valid_gesture);
    return result;
  }

  const CredentialEntry* matched = nullptr;
  bool seen_same_origin_other_profile = false;
  bool seen_same_profile_other_origin = false;

  for (const auto& entry : entries_) {
    if (!request.preferred_record_id.empty() &&
        entry.record_id != request.preferred_record_id) {
      continue;
    }
    if (entry.scope.ExactMatch(target)) {
      matched = &entry;
      break;
    }
    if (entry.scope.SameOrigin(target) && !entry.scope.SameProfile(target)) {
      seen_same_origin_other_profile = true;
    } else if (entry.scope.SameProfile(target) && !entry.scope.SameOrigin(target)) {
      seen_same_profile_other_origin = true;
    }
  }

  if (matched == nullptr) {
    if (seen_same_origin_other_profile) {
      result.status = FillStatus::kDeniedCrossProfile;
    } else if (seen_same_profile_other_origin) {
      result.status = FillStatus::kDeniedCrossOrigin;
    } else {
      result.status = FillStatus::kDeniedNoMatchingCredential;
    }
    AppendAuditLocked(request.request_id, ts, AuditEventType::kFillDenied,
                      result.status, kind, target.profile_id, target_origin,
                      request.preferred_record_id, valid_gesture);
    return result;
  }

  const std::string_view field_val = ExtractFieldView(*matched, kind);
  if (field_val.empty()) {
    result.status = FillStatus::kDeniedEmptyFieldValue;
    AppendAuditLocked(request.request_id, ts, AuditEventType::kFillDenied,
                      result.status, kind, target.profile_id, target_origin,
                      matched->record_id, valid_gesture);
    return result;
  }

  result.status = FillStatus::kAllowed;
  result.matched_record_id = matched->record_id;
  result.value.Assign(field_val);
  AppendAuditLocked(request.request_id, ts, AuditEventType::kFillAllowed,
                    result.status, kind, target.profile_id, target_origin,
                    matched->record_id, valid_gesture);
  return result;
}

std::vector<AuditRecord> AutofillIsolationVault::GetAuditLog() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return audit_log_;
}

void AutofillIsolationVault::ClearAuditLog() {
  std::lock_guard<std::mutex> lock(mutex_);
  audit_log_.clear();
}

std::size_t AutofillIsolationVault::CountForProfile(
    std::string_view profile_id) const {
  if (profile_id.empty()) {
    return 0U;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  std::size_t count = 0U;
  for (const auto& entry : entries_) {
    if (entry.scope.profile_id == profile_id) {
      ++count;
    }
  }
  return count;
}

void AutofillIsolationVault::AppendAuditLocked(
    std::uint64_t request_id, std::int64_t timestamp_ms,
    AuditEventType event_type, FillStatus status, FieldKind field_kind,
    std::string_view profile_id, std::string_view canonical_origin,
    std::string_view record_id, bool had_user_gesture) {
  if (audit_log_.size() >= policy_.max_audit_entries) {
    audit_log_.erase(audit_log_.begin());
  }
  AuditRecord rec;
  rec.sequence_id = next_sequence_id_++;
  rec.request_id = request_id;
  rec.timestamp_ms = timestamp_ms;
  rec.event_type = event_type;
  rec.status = status;
  rec.field_kind = field_kind;
  rec.profile_id = std::string(
      profile_id.substr(0U, std::min(profile_id.size(), kMaxAuditFieldBytes)));
  rec.canonical_origin = std::string(canonical_origin.substr(
      0U, std::min(canonical_origin.size(), kMaxAuditFieldBytes)));
  rec.record_id = std::string(
      record_id.substr(0U, std::min(record_id.size(), kMaxAuditFieldBytes)));
  rec.had_user_gesture = had_user_gesture;
  rec.reason_code = FillStatusToString(status);
  audit_log_.push_back(std::move(rec));
}

}  // namespace prism::autofill_vault

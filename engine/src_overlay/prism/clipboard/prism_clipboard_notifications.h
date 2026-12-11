// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_CLIPBOARD_PRISM_CLIPBOARD_NOTIFICATIONS_H_
#define PRISM_CLIPBOARD_PRISM_CLIPBOARD_NOTIFICATIONS_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace prism::clipboard {

inline constexpr std::uint64_t kDefaultTransientActivationWindowMs = 5000;
inline constexpr std::uint64_t kDefaultMinOperationIntervalMs = 100;
inline constexpr std::size_t kDefaultMaxClipboardTextBytes = 1024U * 1024U;
inline constexpr std::size_t kDefaultMaxActiveNotifications = 64U;

enum class PlatformClass : std::uint8_t {
  kWindowsDesktop = 0,
  kMacOSDesktop = 1,
  kLinuxDesktop = 2,
  kAndroidMobile = 3,
  kIOSMobile = 4,
};

enum class PermissionState : std::uint8_t {
  kDefault = 0,
  kDenied = 1,
  kGranted = 2,
};

enum class ClipboardIsolationScope : std::uint8_t {
  kPerProfile = 0,
  kPerOrigin = 1,
};

enum class ClipboardError : std::uint8_t {
  kNone = 0,
  kInsecureContext = 1,
  kDocumentNotFocused = 2,
  kDocumentNotVisible = 3,
  kUserActivationRequired = 4,
  kPermissionDenied = 5,
  kRateLimited = 6,
  kPayloadTooLarge = 7,
  kInvalidOrigin = 8,
};

enum class NotificationError : std::uint8_t {
  kNone = 0,
  kApiUnavailable = 1,
  kInsecureContext = 2,
  kPermissionDenied = 3,
  kPermissionDefault = 4,
  kUserActivationRequired = 5,
  kDocumentNotFocused = 6,
  kDocumentNotVisible = 7,
  kInvalidOrigin = 8,
  kInvalidTitle = 9,
  kQuotaExceeded = 10,
};

enum class NotificationPromptPolicy : std::uint8_t {
  kSilentDefault = 0,
  kAutoDeny = 1,
  kAutoGrantForTesting = 2,
};

struct UserActivationState {
  bool sticky_activated = false;
  std::optional<std::uint64_t> last_activation_ms = std::nullopt;
  std::uint64_t activation_sequence = 0;
  std::uint64_t last_consumed_sequence = 0;

  void NotifyUserGesture(std::uint64_t now_ms) noexcept;
  [[nodiscard]] bool HasTransientActivation(
      std::uint64_t now_ms,
      std::uint64_t window_ms = kDefaultTransientActivationWindowMs) const noexcept;
  [[nodiscard]] bool HasUnconsumedTransientActivation(
      std::uint64_t now_ms,
      std::uint64_t window_ms = kDefaultTransientActivationWindowMs) const noexcept;
  bool ConsumeTransientActivation(
      std::uint64_t now_ms,
      std::uint64_t window_ms = kDefaultTransientActivationWindowMs) noexcept;
};

struct ExecutionContext {
  std::string origin;
  bool is_secure_context = false;
  bool document_focused = false;
  bool document_visible = false;
  bool is_cross_origin_subframe = false;
  bool clipboard_read_delegated = true;
  bool clipboard_write_delegated = true;
  bool is_standalone_pwa = false;
};

struct ClipboardPolicy {
  ClipboardIsolationScope isolation_scope = ClipboardIsolationScope::kPerOrigin;
  std::uint64_t transient_activation_window_ms = kDefaultTransientActivationWindowMs;
  std::uint64_t min_operation_interval_ms = kDefaultMinOperationIntervalMs;
  std::size_t max_text_bytes = kDefaultMaxClipboardTextBytes;
  bool require_transient_activation_for_read = true;
  bool require_transient_activation_for_write = true;
  bool consume_activation_on_read = true;
  bool consume_activation_on_write = false;
  bool require_explicit_read_permission = true;
};

struct NotificationPolicy {
  NotificationPromptPolicy prompt_policy = NotificationPromptPolicy::kSilentDefault;
  std::uint64_t transient_activation_window_ms = kDefaultTransientActivationWindowMs;
  std::size_t max_active_notifications = kDefaultMaxActiveNotifications;
  bool require_user_activation_for_request = true;
  bool require_focus_for_request = true;
  bool expose_default_in_private_mode = false;
};

struct ModuleConfig {
  PlatformClass platform = PlatformClass::kLinuxDesktop;
  bool is_private_browsing = false;
  ClipboardPolicy clipboard_policy{};
  NotificationPolicy notification_policy{};
};

struct PlatformNotificationCapabilities {
  bool api_exposed = true;
  bool supports_actions = true;
  std::uint32_t max_actions = 2;
  bool supports_silent_flag = true;
  bool supports_badge = false;
  bool supports_vibrate = false;
};

struct ClipboardReadResult {
  bool ok = false;
  ClipboardError error = ClipboardError::kNone;
  std::string text;
  std::string_view dom_exception_name;
  std::string_view message;
};

struct ClipboardWriteResult {
  bool ok = false;
  ClipboardError error = ClipboardError::kNone;
  std::string_view dom_exception_name;
  std::string_view message;
};

struct NotificationAction {
  std::string action;
  std::string title;
  std::string icon;
};

struct NotificationRequest {
  std::string title;
  std::string body;
  std::string tag;
  std::string lang;
  std::string dir = "auto";
  bool silent = false;
  bool require_interaction = false;
  std::vector<NotificationAction> actions;
};

struct SyntheticNotification {
  std::uint64_t id = 0;
  std::string origin;
  std::string title;
  std::string body;
  std::string tag;
  std::string lang;
  std::string dir;
  bool silent = false;
  bool require_interaction = false;
  std::uint64_t created_at_ms = 0;
  std::vector<NotificationAction> actions;
};

struct NotificationPermissionResult {
  bool api_exposed = true;
  PermissionState permission = PermissionState::kDefault;
  NotificationError error = NotificationError::kNone;
  std::string_view permission_string;
};

struct NotificationCreateResult {
  bool ok = false;
  NotificationError error = NotificationError::kNone;
  std::string_view dom_exception_name;
  std::string_view message;
  std::optional<SyntheticNotification> notification = std::nullopt;
  std::size_t truncated_action_count = 0;
};

struct AuditStats {
  std::uint64_t clipboard_reads_succeeded = 0;
  std::uint64_t clipboard_writes_succeeded = 0;
  std::uint64_t clipboard_blocked_insecure = 0;
  std::uint64_t clipboard_blocked_unfocused = 0;
  std::uint64_t clipboard_blocked_invisible = 0;
  std::uint64_t clipboard_blocked_unactivated = 0;
  std::uint64_t clipboard_blocked_permission = 0;
  std::uint64_t clipboard_blocked_rate_limit = 0;
  std::uint64_t clipboard_blocked_payload_size = 0;
  std::uint64_t notification_permission_queries = 0;
  std::uint64_t notification_permission_requests_blocked = 0;
  std::uint64_t notifications_created = 0;
  std::uint64_t notifications_blocked = 0;
};

[[nodiscard]] std::string_view PermissionStateToString(PermissionState state) noexcept;
[[nodiscard]] std::string_view ClipboardErrorToDomException(ClipboardError error) noexcept;
[[nodiscard]] std::string_view NotificationErrorToDomException(NotificationError error) noexcept;
[[nodiscard]] PlatformNotificationCapabilities GetPlatformNotificationCapabilities(
    PlatformClass platform,
    bool is_standalone_pwa = false) noexcept;

// Verifies that a clipboard read respects profile isolation and rejects
// unsanitized W3C "web custom" MIME formats across origins.
[[nodiscard]] bool VerifyClipboardCustomFormatIsolation(
    const std::string& profile_a,
    const std::string& profile_b,
    const std::string& mime_type);

class PrismClipboardNotificationsController {
 public:
  explicit PrismClipboardNotificationsController(ModuleConfig config = {});

  [[nodiscard]] const ModuleConfig& config() const noexcept { return config_; }
  [[nodiscard]] const AuditStats& stats() const noexcept { return stats_; }

  void SetClipboardReadPermission(std::string_view origin, PermissionState state);
  [[nodiscard]] PermissionState GetClipboardReadPermission(
      std::string_view origin) const noexcept;

  void SetNotificationPermission(std::string_view origin, PermissionState state);

  [[nodiscard]] ClipboardWriteResult WriteText(
      const ExecutionContext& ctx,
      UserActivationState& activation,
      std::string_view text,
      std::uint64_t now_ms);

  [[nodiscard]] ClipboardReadResult ReadText(
      const ExecutionContext& ctx,
      UserActivationState& activation,
      std::uint64_t now_ms);

  void ClearVirtualClipboard() noexcept;

  [[nodiscard]] PlatformNotificationCapabilities NotificationCapabilities(
      const ExecutionContext& ctx) const noexcept;

  [[nodiscard]] std::uint32_t NotificationMaxActions(
      const ExecutionContext& ctx) const noexcept;

  [[nodiscard]] NotificationPermissionResult GetNotificationPermission(
      const ExecutionContext& ctx);

  [[nodiscard]] NotificationPermissionResult RequestNotificationPermission(
      const ExecutionContext& ctx,
      UserActivationState& activation,
      std::uint64_t now_ms);

  [[nodiscard]] NotificationCreateResult CreateNotification(
      const ExecutionContext& ctx,
      const NotificationRequest& request,
      std::uint64_t now_ms);

  bool CloseNotification(std::uint64_t notification_id);
  [[nodiscard]] std::vector<SyntheticNotification> ActiveNotifications(
      std::string_view origin_filter = {}) const;

 private:
  struct TransparentStringHash {
    using is_transparent = void;
    [[nodiscard]] std::size_t operator()(std::string_view sv) const noexcept {
      return std::hash<std::string_view>{}(sv);
    }
    [[nodiscard]] std::size_t operator()(const std::string& s) const noexcept {
      return std::hash<std::string_view>{}(s);
    }
  };

  template <typename Value>
  using StringMap = std::unordered_map<std::string,
                                       Value,
                                       TransparentStringHash,
                                       std::equal_to<>>;

  [[nodiscard]] static bool IsValidOrigin(std::string_view origin) noexcept;
  [[nodiscard]] bool CheckRateLimit(std::string_view origin,
                                    std::uint64_t now_ms) const noexcept;
  [[nodiscard]] std::string_view ResolveClipboardBucketKey(
      std::string_view origin) const noexcept;

  ModuleConfig config_;
  AuditStats stats_{};

  StringMap<std::string> virtual_clipboard_;
  StringMap<PermissionState> clipboard_read_permissions_;
  StringMap<PermissionState> notification_permissions_;
  StringMap<std::uint64_t> last_clipboard_op_ms_;
  std::vector<SyntheticNotification> active_notifications_;
  std::uint64_t next_notification_id_ = 1;
};

}  // namespace prism::clipboard

#endif  // PRISM_CLIPBOARD_PRISM_CLIPBOARD_NOTIFICATIONS_H_

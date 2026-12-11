// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_clipboard_notifications.h"

#include <algorithm>
#include <utility>

namespace prism::clipboard {

namespace {

constexpr std::string_view kProfileClipboardKey = "__prism_profile_clipboard__";

[[nodiscard]] bool IsAllowedNotificationDir(std::string_view dir) noexcept {
  return dir == "auto" || dir == "ltr" || dir == "rtl";
}

[[nodiscard]] constexpr char ToLowerAscii(char c) noexcept {
  return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
}

[[nodiscard]] constexpr bool IsAsciiWhitespace(char c) noexcept {
  return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
}

[[nodiscard]] constexpr bool IsAsciiControl(char c) noexcept {
  const auto uc = static_cast<unsigned char>(c);
  return uc < 0x20U || uc == 0x7FU;
}

[[nodiscard]] constexpr bool IsMimeTokenChar(char c) noexcept {
  const auto uc = static_cast<unsigned char>(c);
  if ((uc >= 'a' && uc <= 'z') || (uc >= 'A' && uc <= 'Z') || (uc >= '0' && uc <= '9')) {
    return true;
  }
  switch (c) {
    case '!': case '#': case '$': case '&': case '-':
    case '^': case '_': case '.': case '+':
      return true;
    default:
      return false;
  }
}

[[nodiscard]] std::string_view TrimAsciiWhitespace(std::string_view sv) noexcept {
  while (!sv.empty() && IsAsciiWhitespace(sv.front())) {
    sv.remove_prefix(1);
  }
  while (!sv.empty() && IsAsciiWhitespace(sv.back())) {
    sv.remove_suffix(1);
  }
  return sv;
}

[[nodiscard]] bool StartsWithIgnoreCaseAscii(std::string_view sv,
                                             std::string_view prefix) noexcept {
  if (sv.size() < prefix.size()) {
    return false;
  }
  for (std::size_t i = 0; i < prefix.size(); ++i) {
    if (ToLowerAscii(sv[i]) != ToLowerAscii(prefix[i])) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] bool ContainsIgnoreCaseAscii(std::string_view haystack,
                                           std::string_view needle) noexcept {
  if (needle.empty() || haystack.size() < needle.size()) {
    return false;
  }
  for (std::size_t i = 0; i <= haystack.size() - needle.size(); ++i) {
    if (StartsWithIgnoreCaseAscii(haystack.substr(i), needle)) {
      return true;
    }
  }
  return false;
}

}  // namespace

void UserActivationState::NotifyUserGesture(std::uint64_t now_ms) noexcept {
  sticky_activated = true;
  if (!last_activation_ms.has_value() || now_ms >= *last_activation_ms) {
    last_activation_ms = now_ms;
  }
  ++activation_sequence;
}

bool UserActivationState::HasTransientActivation(
    std::uint64_t now_ms,
    std::uint64_t window_ms) const noexcept {
  if (!last_activation_ms.has_value() || now_ms < *last_activation_ms) {
    return false;
  }
  return (now_ms - *last_activation_ms) <= window_ms;
}

bool UserActivationState::HasUnconsumedTransientActivation(
    std::uint64_t now_ms,
    std::uint64_t window_ms) const noexcept {
  return activation_sequence > last_consumed_sequence &&
         HasTransientActivation(now_ms, window_ms);
}

bool UserActivationState::ConsumeTransientActivation(
    std::uint64_t now_ms,
    std::uint64_t window_ms) noexcept {
  if (!HasUnconsumedTransientActivation(now_ms, window_ms)) {
    return false;
  }
  last_consumed_sequence = activation_sequence;
  return true;
}

std::string_view PermissionStateToString(PermissionState state) noexcept {
  switch (state) {
    case PermissionState::kDefault:
      return "default";
    case PermissionState::kDenied:
      return "denied";
    case PermissionState::kGranted:
      return "granted";
  }
  return "default";
}

std::string_view ClipboardErrorToDomException(ClipboardError error) noexcept {
  switch (error) {
    case ClipboardError::kNone:
      return "";
    case ClipboardError::kInsecureContext:
    case ClipboardError::kInvalidOrigin:
      return "SecurityError";
    case ClipboardError::kDocumentNotFocused:
    case ClipboardError::kDocumentNotVisible:
    case ClipboardError::kUserActivationRequired:
    case ClipboardError::kPermissionDenied:
    case ClipboardError::kRateLimited:
      return "NotAllowedError";
    case ClipboardError::kPayloadTooLarge:
      return "QuotaExceededError";
  }
  return "NotAllowedError";
}

std::string_view NotificationErrorToDomException(NotificationError error) noexcept {
  switch (error) {
    case NotificationError::kNone:
      return "";
    case NotificationError::kApiUnavailable:
      return "ReferenceError";
    case NotificationError::kInsecureContext:
    case NotificationError::kInvalidOrigin:
      return "SecurityError";
    case NotificationError::kPermissionDenied:
    case NotificationError::kPermissionDefault:
    case NotificationError::kUserActivationRequired:
    case NotificationError::kDocumentNotFocused:
    case NotificationError::kDocumentNotVisible:
      return "NotAllowedError";
    case NotificationError::kInvalidTitle:
      return "TypeError";
    case NotificationError::kQuotaExceeded:
      return "QuotaExceededError";
  }
  return "NotAllowedError";
}

PlatformNotificationCapabilities GetPlatformNotificationCapabilities(
    PlatformClass platform,
    bool is_standalone_pwa) noexcept {
  switch (platform) {
    case PlatformClass::kWindowsDesktop:
    case PlatformClass::kMacOSDesktop:
    case PlatformClass::kLinuxDesktop:
      return PlatformNotificationCapabilities{
          .api_exposed = true,
          .supports_actions = true,
          .max_actions = 2,
          .supports_silent_flag = true,
          .supports_badge = false,
          .supports_vibrate = false,
      };
    case PlatformClass::kAndroidMobile:
      return PlatformNotificationCapabilities{
          .api_exposed = true,
          .supports_actions = true,
          .max_actions = 2,
          .supports_silent_flag = true,
          .supports_badge = true,
          .supports_vibrate = true,
      };
    case PlatformClass::kIOSMobile:
      return PlatformNotificationCapabilities{
          .api_exposed = is_standalone_pwa,
          .supports_actions = false,
          .max_actions = 0,
          .supports_silent_flag = is_standalone_pwa,
          .supports_badge = false,
          .supports_vibrate = false,
      };
  }
  return PlatformNotificationCapabilities{};
}

PrismClipboardNotificationsController::PrismClipboardNotificationsController(
    ModuleConfig config)
    : config_(std::move(config)) {}

void PrismClipboardNotificationsController::SetClipboardReadPermission(
    std::string_view origin,
    PermissionState state) {
  if (!IsValidOrigin(origin)) {
    return;
  }
  clipboard_read_permissions_[std::string(origin)] = state;
}

PermissionState PrismClipboardNotificationsController::GetClipboardReadPermission(
    std::string_view origin) const noexcept {
  const auto it = clipboard_read_permissions_.find(origin);
  if (it == clipboard_read_permissions_.end()) {
    return PermissionState::kDefault;
  }
  return it->second;
}

void PrismClipboardNotificationsController::SetNotificationPermission(
    std::string_view origin,
    PermissionState state) {
  if (!IsValidOrigin(origin)) {
    return;
  }
  notification_permissions_[std::string(origin)] = state;
}

ClipboardWriteResult PrismClipboardNotificationsController::WriteText(
    const ExecutionContext& ctx,
    UserActivationState& activation,
    std::string_view text,
    std::uint64_t now_ms) {
  auto fail = [](ClipboardError err, std::string_view msg) -> ClipboardWriteResult {
    return ClipboardWriteResult{
        .ok = false,
        .error = err,
        .dom_exception_name = ClipboardErrorToDomException(err),
        .message = msg,
    };
  };

  if (!IsValidOrigin(ctx.origin)) {
    return fail(ClipboardError::kInvalidOrigin, "Origin is empty or opaque.");
  }
  if (!ctx.is_secure_context) {
    ++stats_.clipboard_blocked_insecure;
    return fail(ClipboardError::kInsecureContext,
                "Clipboard API requires a secure context.");
  }
  if (ctx.is_cross_origin_subframe && !ctx.clipboard_write_delegated) {
    ++stats_.clipboard_blocked_permission;
    return fail(ClipboardError::kPermissionDenied,
                "Clipboard write is blocked by Permissions-Policy.");
  }
  if (!ctx.document_visible) {
    ++stats_.clipboard_blocked_invisible;
    return fail(ClipboardError::kDocumentNotVisible,
                "Document is not visible.");
  }
  if (!ctx.document_focused) {
    ++stats_.clipboard_blocked_unfocused;
    return fail(ClipboardError::kDocumentNotFocused,
                "Document is not focused.");
  }

  const auto& policy = config_.clipboard_policy;
  if (policy.require_transient_activation_for_write) {
    const bool has_activation =
        policy.consume_activation_on_write
            ? activation.HasUnconsumedTransientActivation(
                  now_ms, policy.transient_activation_window_ms)
            : activation.HasTransientActivation(
                  now_ms, policy.transient_activation_window_ms);
    if (!has_activation) {
      ++stats_.clipboard_blocked_unactivated;
      return fail(ClipboardError::kUserActivationRequired,
                  "Clipboard write requires transient user activation.");
    }
  }

  if (text.size() > policy.max_text_bytes) {
    ++stats_.clipboard_blocked_payload_size;
    return fail(ClipboardError::kPayloadTooLarge,
                "Clipboard write payload exceeds maximum allowed size.");
  }

  if (!CheckRateLimit(ctx.origin, now_ms)) {
    ++stats_.clipboard_blocked_rate_limit;
    return fail(ClipboardError::kRateLimited,
                "Clipboard write rate limit exceeded.");
  }

  if (policy.require_transient_activation_for_write &&
      policy.consume_activation_on_write) {
    (void)activation.ConsumeTransientActivation(
        now_ms, policy.transient_activation_window_ms);
  }

  virtual_clipboard_[std::string(ResolveClipboardBucketKey(ctx.origin))] =
      std::string(text);
  last_clipboard_op_ms_[ctx.origin] = now_ms;
  ++stats_.clipboard_writes_succeeded;

  return ClipboardWriteResult{
      .ok = true,
      .error = ClipboardError::kNone,
      .dom_exception_name = "",
      .message = "",
  };
}

ClipboardReadResult PrismClipboardNotificationsController::ReadText(
    const ExecutionContext& ctx,
    UserActivationState& activation,
    std::uint64_t now_ms) {
  auto fail = [](ClipboardError err, std::string_view msg) -> ClipboardReadResult {
    return ClipboardReadResult{
        .ok = false,
        .error = err,
        .text = {},
        .dom_exception_name = ClipboardErrorToDomException(err),
        .message = msg,
    };
  };

  if (!IsValidOrigin(ctx.origin)) {
    return fail(ClipboardError::kInvalidOrigin, "Origin is empty or opaque.");
  }
  if (!ctx.is_secure_context) {
    ++stats_.clipboard_blocked_insecure;
    return fail(ClipboardError::kInsecureContext,
                "Clipboard API requires a secure context.");
  }
  if (ctx.is_cross_origin_subframe && !ctx.clipboard_read_delegated) {
    ++stats_.clipboard_blocked_permission;
    return fail(ClipboardError::kPermissionDenied,
                "Clipboard read is blocked by Permissions-Policy.");
  }
  if (!ctx.document_visible) {
    ++stats_.clipboard_blocked_invisible;
    return fail(ClipboardError::kDocumentNotVisible,
                "Document is not visible.");
  }
  if (!ctx.document_focused) {
    ++stats_.clipboard_blocked_unfocused;
    return fail(ClipboardError::kDocumentNotFocused,
                "Document is not focused.");
  }

  const auto& policy = config_.clipboard_policy;
  if (policy.require_transient_activation_for_read) {
    const bool has_activation =
        policy.consume_activation_on_read
            ? activation.HasUnconsumedTransientActivation(
                  now_ms, policy.transient_activation_window_ms)
            : activation.HasTransientActivation(
                  now_ms, policy.transient_activation_window_ms);
    if (!has_activation) {
      ++stats_.clipboard_blocked_unactivated;
      return fail(ClipboardError::kUserActivationRequired,
                  "Clipboard read requires transient user activation.");
    }
  }

  const PermissionState perm = GetClipboardReadPermission(ctx.origin);
  if (perm == PermissionState::kDenied ||
      (policy.require_explicit_read_permission &&
       perm != PermissionState::kGranted)) {
    ++stats_.clipboard_blocked_permission;
    return fail(ClipboardError::kPermissionDenied,
                "Clipboard read permission not granted.");
  }

  if (!CheckRateLimit(ctx.origin, now_ms)) {
    ++stats_.clipboard_blocked_rate_limit;
    return fail(ClipboardError::kRateLimited,
                "Clipboard read rate limit exceeded.");
  }

  if (policy.require_transient_activation_for_read &&
      policy.consume_activation_on_read) {
    (void)activation.ConsumeTransientActivation(
        now_ms, policy.transient_activation_window_ms);
  }

  last_clipboard_op_ms_[ctx.origin] = now_ms;
  ++stats_.clipboard_reads_succeeded;

  const auto it = virtual_clipboard_.find(ResolveClipboardBucketKey(ctx.origin));
  std::string payload = (it != virtual_clipboard_.end()) ? it->second : std::string{};

  return ClipboardReadResult{
      .ok = true,
      .error = ClipboardError::kNone,
      .text = std::move(payload),
      .dom_exception_name = "",
      .message = "",
  };
}

void PrismClipboardNotificationsController::ClearVirtualClipboard() noexcept {
  virtual_clipboard_.clear();
}

PlatformNotificationCapabilities
PrismClipboardNotificationsController::NotificationCapabilities(
    const ExecutionContext& ctx) const noexcept {
  return GetPlatformNotificationCapabilities(config_.platform,
                                             ctx.is_standalone_pwa);
}

std::uint32_t PrismClipboardNotificationsController::NotificationMaxActions(
    const ExecutionContext& ctx) const noexcept {
  return NotificationCapabilities(ctx).max_actions;
}

NotificationPermissionResult
PrismClipboardNotificationsController::GetNotificationPermission(
    const ExecutionContext& ctx) {
  ++stats_.notification_permission_queries;

  const PlatformNotificationCapabilities caps = NotificationCapabilities(ctx);
  if (!caps.api_exposed) {
    return NotificationPermissionResult{
        .api_exposed = false,
        .permission = PermissionState::kDenied,
        .error = NotificationError::kApiUnavailable,
        .permission_string = PermissionStateToString(PermissionState::kDenied),
    };
  }

  if (!IsValidOrigin(ctx.origin) || !ctx.is_secure_context) {
    return NotificationPermissionResult{
        .api_exposed = true,
        .permission = PermissionState::kDenied,
        .error = ctx.is_secure_context ? NotificationError::kInvalidOrigin
                                       : NotificationError::kInsecureContext,
        .permission_string = PermissionStateToString(PermissionState::kDenied),
    };
  }

  if (config_.is_private_browsing &&
      !config_.notification_policy.expose_default_in_private_mode) {
    return NotificationPermissionResult{
        .api_exposed = true,
        .permission = PermissionState::kDenied,
        .error = NotificationError::kNone,
        .permission_string = PermissionStateToString(PermissionState::kDenied),
    };
  }

  const auto it = notification_permissions_.find(ctx.origin);
  const PermissionState state =
      (it != notification_permissions_.end()) ? it->second : PermissionState::kDefault;

  return NotificationPermissionResult{
      .api_exposed = true,
      .permission = state,
      .error = NotificationError::kNone,
      .permission_string = PermissionStateToString(state),
  };
}

NotificationPermissionResult
PrismClipboardNotificationsController::RequestNotificationPermission(
    const ExecutionContext& ctx,
    UserActivationState& activation,
    std::uint64_t now_ms) {
  const NotificationPermissionResult current = GetNotificationPermission(ctx);
  if (!current.api_exposed || current.error != NotificationError::kNone) {
    ++stats_.notification_permission_requests_blocked;
    return current;
  }

  if (current.permission != PermissionState::kDefault) {
    return current;
  }

  const auto& policy = config_.notification_policy;
  if (policy.require_focus_for_request) {
    if (!ctx.document_visible) {
      ++stats_.notification_permission_requests_blocked;
      return NotificationPermissionResult{
          .api_exposed = true,
          .permission = PermissionState::kDefault,
          .error = NotificationError::kDocumentNotVisible,
          .permission_string = PermissionStateToString(PermissionState::kDefault),
      };
    }
    if (!ctx.document_focused) {
      ++stats_.notification_permission_requests_blocked;
      return NotificationPermissionResult{
          .api_exposed = true,
          .permission = PermissionState::kDefault,
          .error = NotificationError::kDocumentNotFocused,
          .permission_string = PermissionStateToString(PermissionState::kDefault),
      };
    }
  }

  if (policy.require_user_activation_for_request &&
      !activation.HasTransientActivation(now_ms, policy.transient_activation_window_ms)) {
    ++stats_.notification_permission_requests_blocked;
    return NotificationPermissionResult{
        .api_exposed = true,
        .permission = PermissionState::kDefault,
        .error = NotificationError::kUserActivationRequired,
        .permission_string = PermissionStateToString(PermissionState::kDefault),
    };
  }

  PermissionState resolved = PermissionState::kDefault;
  switch (policy.prompt_policy) {
    case NotificationPromptPolicy::kSilentDefault:
      resolved = PermissionState::kDefault;
      break;
    case NotificationPromptPolicy::kAutoDeny:
      resolved = PermissionState::kDenied;
      notification_permissions_[ctx.origin] = resolved;
      break;
    case NotificationPromptPolicy::kAutoGrantForTesting:
      resolved = PermissionState::kGranted;
      notification_permissions_[ctx.origin] = resolved;
      break;
  }

  return NotificationPermissionResult{
      .api_exposed = true,
      .permission = resolved,
      .error = NotificationError::kNone,
      .permission_string = PermissionStateToString(resolved),
  };
}

NotificationCreateResult PrismClipboardNotificationsController::CreateNotification(
    const ExecutionContext& ctx,
    const NotificationRequest& request,
    std::uint64_t now_ms) {
  auto fail = [&](NotificationError err, std::string_view msg) -> NotificationCreateResult {
    ++stats_.notifications_blocked;
    return NotificationCreateResult{
        .ok = false,
        .error = err,
        .dom_exception_name = NotificationErrorToDomException(err),
        .message = msg,
        .notification = std::nullopt,
        .truncated_action_count = 0,
    };
  };

  const PlatformNotificationCapabilities caps = NotificationCapabilities(ctx);
  if (!caps.api_exposed) {
    return fail(NotificationError::kApiUnavailable,
                "Notification API is not exposed on this platform context.");
  }
  if (!IsValidOrigin(ctx.origin)) {
    return fail(NotificationError::kInvalidOrigin, "Origin is empty or opaque.");
  }
  if (!ctx.is_secure_context) {
    return fail(NotificationError::kInsecureContext,
                "Notifications require a secure context.");
  }
  if (request.title.empty()) {
    return fail(NotificationError::kInvalidTitle,
                "Notification title must not be empty.");
  }

  const NotificationPermissionResult perm = GetNotificationPermission(ctx);
  if (perm.permission == PermissionState::kDenied) {
    return fail(NotificationError::kPermissionDenied,
                "Notification permission is denied.");
  }
  if (perm.permission != PermissionState::kGranted) {
    return fail(NotificationError::kPermissionDefault,
                "Notification permission has not been granted.");
  }

  if (config_.notification_policy.max_active_notifications == 0) {
    return fail(NotificationError::kQuotaExceeded,
                "Active notification quota exceeded.");
  }

  if (!request.tag.empty()) {
    active_notifications_.erase(
        std::remove_if(active_notifications_.begin(), active_notifications_.end(),
                       [&](const SyntheticNotification& existing) {
                         return existing.origin == ctx.origin && existing.tag == request.tag;
                       }),
        active_notifications_.end());
  }

  if (active_notifications_.size() >= config_.notification_policy.max_active_notifications) {
    return fail(NotificationError::kQuotaExceeded,
                "Active notification quota exceeded.");
  }

  std::vector<NotificationAction> bounded_actions;
  std::size_t truncated = 0;
  if (caps.supports_actions && caps.max_actions > 0) {
    const std::size_t limit = std::min<std::size_t>(request.actions.size(), caps.max_actions);
    bounded_actions.assign(request.actions.begin(),
                           request.actions.begin() + static_cast<std::ptrdiff_t>(limit));
    truncated = request.actions.size() - limit;
  } else {
    truncated = request.actions.size();
  }

  SyntheticNotification notif{
      .id = next_notification_id_++,
      .origin = ctx.origin,
      .title = request.title,
      .body = request.body,
      .tag = request.tag,
      .lang = request.lang,
      .dir = IsAllowedNotificationDir(request.dir) ? request.dir : std::string("auto"),
      .silent = caps.supports_silent_flag ? request.silent : false,
      .require_interaction = request.require_interaction,
      .created_at_ms = now_ms,
      .actions = std::move(bounded_actions),
  };

  active_notifications_.push_back(notif);
  ++stats_.notifications_created;

  return NotificationCreateResult{
      .ok = true,
      .error = NotificationError::kNone,
      .dom_exception_name = "",
      .message = "",
      .notification = std::move(notif),
      .truncated_action_count = truncated,
  };
}

bool PrismClipboardNotificationsController::CloseNotification(std::uint64_t notification_id) {
  const auto old_size = active_notifications_.size();
  active_notifications_.erase(
      std::remove_if(active_notifications_.begin(), active_notifications_.end(),
                     [&](const SyntheticNotification& n) { return n.id == notification_id; }),
      active_notifications_.end());
  return active_notifications_.size() < old_size;
}

std::vector<SyntheticNotification> PrismClipboardNotificationsController::ActiveNotifications(
    std::string_view origin_filter) const {
  if (origin_filter.empty()) {
    return active_notifications_;
  }
  std::vector<SyntheticNotification> out;
  for (const auto& n : active_notifications_) {
    if (n.origin == origin_filter) {
      out.push_back(n);
    }
  }
  return out;
}

bool PrismClipboardNotificationsController::IsValidOrigin(std::string_view origin) noexcept {
  if (origin.empty() || origin == "null") {
    return false;
  }
  for (const char c : origin) {
    if (IsAsciiControl(c) || IsAsciiWhitespace(c)) {
      return false;
    }
  }
  const std::size_t scheme_sep = origin.find("://");
  return scheme_sep != std::string_view::npos &&
         scheme_sep > 0U &&
         scheme_sep + 3U < origin.size();
}

bool PrismClipboardNotificationsController::CheckRateLimit(
    std::string_view origin,
    std::uint64_t now_ms) const noexcept {
  const auto min_interval = config_.clipboard_policy.min_operation_interval_ms;
  if (min_interval == 0) {
    return true;
  }
  const auto it = last_clipboard_op_ms_.find(origin);
  if (it == last_clipboard_op_ms_.end()) {
    return true;
  }
  if (now_ms < it->second) {
    return false;
  }
  return (now_ms - it->second) >= min_interval;
}

std::string_view PrismClipboardNotificationsController::ResolveClipboardBucketKey(
    std::string_view origin) const noexcept {
  if (config_.clipboard_policy.isolation_scope == ClipboardIsolationScope::kPerProfile) {
    return kProfileClipboardKey;
  }
  return origin;
}

bool VerifyClipboardCustomFormatIsolation(const std::string& profile_a,
                                          const std::string& profile_b,
                                          const std::string& mime_type) {
  const std::string_view norm_profile_a = TrimAsciiWhitespace(profile_a);
  const std::string_view norm_profile_b = TrimAsciiWhitespace(profile_b);
  if (norm_profile_a.empty() || norm_profile_b.empty()) {
    return false;
  }
  // Strictly reject cross-profile clipboard reads.
  if (norm_profile_a != norm_profile_b) {
    return false;
  }
  for (const char c : norm_profile_a) {
    if (IsAsciiControl(c)) {
      return false;
    }
  }

  for (const char c : mime_type) {
    if (IsAsciiControl(c)) {
      return false;
    }
  }

  const std::string_view trimmed = TrimAsciiWhitespace(mime_type);
  if (trimmed.empty()) {
    return false;
  }

  // Extract MIME essence before any ';' parameters.
  const std::size_t semi_pos = trimmed.find(';');
  const std::string_view essence = TrimAsciiWhitespace(
      semi_pos == std::string_view::npos ? trimmed : trimmed.substr(0, semi_pos));
  if (essence.empty()) {
    return false;
  }

  // Reject unsanitized W3C "web custom" clipboard formats across origins.
  if (StartsWithIgnoreCaseAscii(essence, "web ") ||
      StartsWithIgnoreCaseAscii(essence, "web+") ||
      StartsWithIgnoreCaseAscii(essence, "web-custom") ||
      ContainsIgnoreCaseAscii(essence, "web custom") ||
      ContainsIgnoreCaseAscii(essence, "x-web-custom")) {
    return false;
  }

  // Require a well-formed standard type/subtype token without embedded spaces.
  const std::size_t slash_pos = essence.find('/');
  if (slash_pos == std::string_view::npos || slash_pos == 0 ||
      slash_pos + 1 >= essence.size() ||
      essence.find('/', slash_pos + 1) != std::string_view::npos) {
    return false;
  }

  const std::string_view type_part = essence.substr(0, slash_pos);
  const std::string_view subtype_part = essence.substr(slash_pos + 1);
  for (const char c : type_part) {
    if (!IsMimeTokenChar(c)) {
      return false;
    }
  }
  for (const char c : subtype_part) {
    if (!IsMimeTokenChar(c)) {
      return false;
    }
  }

  return true;
}

}  // namespace prism::clipboard

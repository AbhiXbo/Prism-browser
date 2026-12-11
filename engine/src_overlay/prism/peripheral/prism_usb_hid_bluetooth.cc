// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_usb_hid_bluetooth.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prism::peripheral {
namespace {

constexpr std::size_t kMaxSanitizedStringLen = 64;
constexpr std::size_t kMaxCollectionsPerHidDevice = 16;
constexpr std::size_t kMaxServicesPerBluetoothDevice = 16;
constexpr std::size_t kMaxVirtualDevices = 256;

constexpr std::uint64_t Fnv1a64(std::string_view data,
                                std::uint64_t seed = 14695981039346656037ULL) noexcept {
  std::uint64_t hash = seed;
  for (char raw : data) {
    hash ^= static_cast<std::uint64_t>(static_cast<unsigned char>(raw));
    hash *= 1099511628211ULL;
  }
  return hash;
}

constexpr std::uint64_t SplitMix64(std::uint64_t x) noexcept {
  x += 0x9E3779B97F4A7C15ULL;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
  return x ^ (x >> 31);
}

std::string SanitizePrintableString(std::string_view input,
                                    std::size_t max_len = kMaxSanitizedStringLen) {
  std::string out;
  out.reserve(std::min(input.size(), max_len));
  for (char raw : input) {
    if (out.size() >= max_len) break;
    const auto ch = static_cast<unsigned char>(raw);
    if (ch >= 0x20U && ch <= 0x7EU) {
      out.push_back(static_cast<char>(ch));
    }
  }
  return out;
}

std::string EncodeOpaqueBase64Url(std::uint64_t hi, std::uint64_t lo) {
  static constexpr std::array<char, 64> kAlphabet = {
      'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
      'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
      'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
      'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
      '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '-', '_'};
  std::array<std::uint8_t, 16> bytes{};
  for (std::size_t i = 0; i < 8; ++i) {
    bytes[i] = static_cast<std::uint8_t>((hi >> ((7 - i) * 8)) & 0xFFU);
    bytes[8 + i] = static_cast<std::uint8_t>((lo >> ((7 - i) * 8)) & 0xFFU);
  }
  std::string out;
  out.reserve(22);
  std::size_t i = 0;
  while (i + 3 <= bytes.size()) {
    const std::uint32_t triple = (static_cast<std::uint32_t>(bytes[i]) << 16) |
                                 (static_cast<std::uint32_t>(bytes[i + 1]) << 8) |
                                 static_cast<std::uint32_t>(bytes[i + 2]);
    out.push_back(kAlphabet[(triple >> 18) & 0x3FU]);
    out.push_back(kAlphabet[(triple >> 12) & 0x3FU]);
    out.push_back(kAlphabet[(triple >> 6) & 0x3FU]);
    out.push_back(kAlphabet[triple & 0x3FU]);
    i += 3;
  }
  const std::uint32_t rem = static_cast<std::uint32_t>(bytes[15]);
  out.push_back(kAlphabet[(rem >> 2) & 0x3FU]);
  out.push_back(kAlphabet[(rem << 4) & 0x3FU]);
  return out;
}

}  // namespace

UsbDeviceDescriptor SanitizeUsbDescriptor(const UsbDeviceDescriptor& raw) {
  UsbDeviceDescriptor out;
  out.vendor_id = raw.vendor_id;
  out.product_id = raw.product_id;
  out.device_class = raw.device_class;
  out.device_subclass = raw.device_subclass;
  out.device_protocol = raw.device_protocol;
  out.usb_version_major = raw.usb_version_major;
  out.usb_version_minor = raw.usb_version_minor;
  out.usb_version_subminor = raw.usb_version_subminor;
  out.manufacturer_name = SanitizePrintableString(raw.manufacturer_name);
  out.product_name = SanitizePrintableString(raw.product_name);
  out.serial_number.clear();
  return out;
}

HidDeviceDescriptor SanitizeHidDescriptor(const HidDeviceDescriptor& raw) {
  HidDeviceDescriptor out;
  out.vendor_id = raw.vendor_id;
  out.product_id = raw.product_id;
  out.product_name = SanitizePrintableString(raw.product_name);
  out.opened = false;
  const std::size_t count = std::min(raw.collections.size(), kMaxCollectionsPerHidDevice);
  out.collections.reserve(count);
  for (std::size_t i = 0; i < count; ++i) {
    out.collections.push_back(raw.collections[i]);
  }
  return out;
}

SerialPortDescriptor SanitizeSerialDescriptor(const SerialPortDescriptor& raw) {
  SerialPortDescriptor out;
  if (raw.usb_vendor_id.has_value() && raw.usb_product_id.has_value()) {
    out.usb_vendor_id = raw.usb_vendor_id;
    out.usb_product_id = raw.usb_product_id;
  }
  return out;
}

std::string DeriveOpaqueBluetoothDeviceId(std::uint64_t profile_seed,
                                          std::string_view origin,
                                          std::string_view logical_key) {
  const std::uint64_t h1 = SplitMix64(
      Fnv1a64(logical_key, Fnv1a64(origin, profile_seed ^ 0xA5A5A5A55A5A5A5AULL)));
  const std::uint64_t h2 = SplitMix64(h1 ^ 0x3C6EF372FE94F82BULL);
  return EncodeOpaqueBase64Url(h1, h2);
}

BluetoothDeviceDescriptor SanitizeBluetoothDescriptor(
    const BluetoothDeviceDescriptor& raw, std::uint64_t profile_seed) {
  BluetoothDeviceDescriptor out;
  const std::string logical_key = raw.id.empty() ? SanitizePrintableString(raw.name) : raw.id;
  out.id = DeriveOpaqueBluetoothDeviceId(profile_seed, "virtual", logical_key);
  out.name = SanitizePrintableString(raw.name);
  out.gatt_connected = false;
  const std::size_t count = std::min(raw.service_uuids.size(), kMaxServicesPerBluetoothDevice);
  out.service_uuids.reserve(count);
  for (std::size_t i = 0; i < count; ++i) {
    std::string u = SanitizePrintableString(raw.service_uuids[i]);
    if (!u.empty()) out.service_uuids.push_back(std::move(u));
  }
  return out;
}

std::string_view DomExceptionName(DomExceptionCode code) noexcept {
  switch (code) {
    case DomExceptionCode::kNone: return "None";
    case DomExceptionCode::kSecurityError: return "SecurityError";
    case DomExceptionCode::kNotFoundError: return "NotFoundError";
    case DomExceptionCode::kNotSupportedError: return "NotSupportedError";
    case DomExceptionCode::kInvalidStateError: return "InvalidStateError";
    case DomExceptionCode::kTypeError: return "TypeError";
  }
  return "UnknownError";
}

bool IsPeripheralApiBlockedByDefault(const std::string& api_name) {
  if (api_name.empty() || api_name.size() > 16U) {
    return false;
  }
  std::string normalized;
  normalized.reserve(api_name.size());
  for (char raw : api_name) {
    const auto ch = static_cast<unsigned char>(raw);
    if (ch >= 'A' && ch <= 'Z') {
      normalized.push_back(static_cast<char>(ch - 'A' + 'a'));
    } else {
      normalized.push_back(static_cast<char>(ch));
    }
  }
  return normalized == "webusb" || normalized == "webhid" ||
         normalized == "webbluetooth" || normalized == "webserial";
}

bool ShouldSuppressBluetoothDiscovery(bool profile_isolated) noexcept {
  return profile_isolated;
}

PeripheralGateController::PeripheralGateController(PeripheralGateConfig config)
    : config_(std::move(config)) {}

void PeripheralGateController::UpdateConfig(const PeripheralGateConfig& config) {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  config_ = config;
}

PeripheralGateConfig PeripheralGateController::GetConfig() const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  return config_;
}

NavigatorPeripheralExposure PeripheralGateController::ComputeBaseExposure(
    PlatformClass platform, EngineProfile engine) noexcept {
  NavigatorPeripheralExposure exp{};
  if (engine != EngineProfile::kChromium) {
    return exp;
  }
  switch (platform) {
    case PlatformClass::kDesktopWindows:
    case PlatformClass::kDesktopMacOS:
    case PlatformClass::kDesktopLinux:
    case PlatformClass::kDesktopChromeOS:
      exp.usb = true;
      exp.hid = true;
      exp.serial = true;
      exp.bluetooth = true;
      break;
    case PlatformClass::kMobileAndroid:
      exp.usb = true;
      exp.hid = false;
      exp.serial = false;
      exp.bluetooth = true;
      break;
    case PlatformClass::kMobileIOS:
    case PlatformClass::kTabletIPadOS:
      break;
  }
  return exp;
}

bool PeripheralGateController::IsPermissionsPolicyAllowed(
    PeripheralApi api, const PermissionsPolicyState& policy) noexcept {
  switch (api) {
    case PeripheralApi::kWebUsb: return policy.usb_allowed;
    case PeripheralApi::kWebHid: return policy.hid_allowed;
    case PeripheralApi::kWebSerial: return policy.serial_allowed;
    case PeripheralApi::kWebBluetooth: return policy.bluetooth_allowed;
  }
  return false;
}

bool PeripheralGateController::ComputeDeterministicBluetoothAvailability(
    const PeripheralGateConfig& cfg) noexcept {
  switch (cfg.bluetooth_availability) {
    case BluetoothAvailabilityMode::kAlwaysTrue:
      return true;
    case BluetoothAvailabilityMode::kAlwaysFalse:
      return false;
    case BluetoothAvailabilityMode::kDeterministicSeeded:
      return (SplitMix64(cfg.profile_seed ^ 0x4254415641494C39ULL) & 1ULL) != 0ULL;
    case BluetoothAvailabilityMode::kAutoFromPlatform:
      switch (cfg.platform) {
        case PlatformClass::kDesktopWindows:
        case PlatformClass::kDesktopMacOS:
        case PlatformClass::kDesktopChromeOS:
        case PlatformClass::kMobileAndroid:
          return true;
        case PlatformClass::kDesktopLinux:
        case PlatformClass::kMobileIOS:
        case PlatformClass::kTabletIPadOS:
          return false;
      }
      return false;
  }
  return false;
}

NavigatorPeripheralExposure PeripheralGateController::GetNavigatorExposure(
    const ExecutionContext& ctx) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (config_.policy != GatePolicy::kCoherentEmpty &&
      config_.policy != GatePolicy::kVirtualAllowlistOnly) {
    return {};
  }
  if (config_.enforce_secure_context && !ctx.is_secure_context) return {};
  return ComputeBaseExposure(config_.platform, config_.engine);
}

bool PeripheralGateController::IsApiExposed(PeripheralApi api, const ExecutionContext& ctx) const {
  const NavigatorPeripheralExposure exp = GetNavigatorExposure(ctx);
  switch (api) {
    case PeripheralApi::kWebUsb: return exp.usb;
    case PeripheralApi::kWebHid: return exp.hid;
    case PeripheralApi::kWebSerial: return exp.serial;
    case PeripheralApi::kWebBluetooth: return exp.bluetooth;
  }
  return false;
}

bool PeripheralGateController::ShouldDispatchHardwareEvent(PeripheralApi api, const ExecutionContext& ctx) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (config_.block_hardware_events || !IsApiExposed(api, ctx)) return false;
  if (config_.enforce_permissions_policy && !IsPermissionsPolicyAllowed(api, ctx.permissions_policy)) return false;
  return config_.policy == GatePolicy::kVirtualAllowlistOnly;
}

ApiResult<std::vector<UsbDeviceDescriptor>> PeripheralGateController::UsbGetDevices(const ExecutionContext& ctx) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!IsApiExposed(PeripheralApi::kWebUsb, ctx)) {
    return ApiResult<std::vector<UsbDeviceDescriptor>>::Err(DomExceptionCode::kNotSupportedError, "WebUSB not exposed");
  }
  if (config_.enforce_permissions_policy && !ctx.permissions_policy.usb_allowed) {
    return ApiResult<std::vector<UsbDeviceDescriptor>>::Err(DomExceptionCode::kSecurityError, "Blocked by Permissions-Policy");
  }
  std::vector<UsbDeviceDescriptor> out;
  if (config_.policy == GatePolicy::kVirtualAllowlistOnly) {
    for (const auto& entry : virtual_usb_) {
      if (!entry.origin.empty() && entry.origin == ctx.origin) {
        out.push_back(entry.device);
      }
    }
  }
  return ApiResult<std::vector<UsbDeviceDescriptor>>::Ok(std::move(out));
}

ApiResult<UsbDeviceDescriptor> PeripheralGateController::UsbRequestDevice(const ExecutionContext& ctx) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!IsApiExposed(PeripheralApi::kWebUsb, ctx)) {
    return ApiResult<UsbDeviceDescriptor>::Err(DomExceptionCode::kNotSupportedError, "WebUSB not exposed");
  }
  if (config_.require_user_gesture_for_prompts && !ctx.has_transient_user_activation) {
    return ApiResult<UsbDeviceDescriptor>::Err(DomExceptionCode::kSecurityError, "Must be handling a user gesture");
  }
  return ApiResult<UsbDeviceDescriptor>::Err(DomExceptionCode::kNotFoundError, "No device selected.");
}

ApiResult<std::vector<HidDeviceDescriptor>> PeripheralGateController::HidGetDevices(const ExecutionContext& ctx) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!IsApiExposed(PeripheralApi::kWebHid, ctx)) {
    return ApiResult<std::vector<HidDeviceDescriptor>>::Err(DomExceptionCode::kNotSupportedError, "WebHID not exposed");
  }
  return ApiResult<std::vector<HidDeviceDescriptor>>::Ok({});
}

ApiResult<std::vector<HidDeviceDescriptor>> PeripheralGateController::HidRequestDevice(const ExecutionContext& ctx) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!IsApiExposed(PeripheralApi::kWebHid, ctx)) {
    return ApiResult<std::vector<HidDeviceDescriptor>>::Err(DomExceptionCode::kNotSupportedError, "WebHID not exposed");
  }
  if (config_.require_user_gesture_for_prompts && !ctx.has_transient_user_activation) {
    return ApiResult<std::vector<HidDeviceDescriptor>>::Err(DomExceptionCode::kSecurityError, "Must be handling a user gesture");
  }
  return ApiResult<std::vector<HidDeviceDescriptor>>::Ok({});
}

ApiResult<std::vector<SerialPortDescriptor>> PeripheralGateController::SerialGetPorts(const ExecutionContext& ctx) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!IsApiExposed(PeripheralApi::kWebSerial, ctx)) {
    return ApiResult<std::vector<SerialPortDescriptor>>::Err(DomExceptionCode::kNotSupportedError, "WebSerial not exposed");
  }
  return ApiResult<std::vector<SerialPortDescriptor>>::Ok({});
}

ApiResult<SerialPortDescriptor> PeripheralGateController::SerialRequestPort(const ExecutionContext& ctx) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!IsApiExposed(PeripheralApi::kWebSerial, ctx)) {
    return ApiResult<SerialPortDescriptor>::Err(DomExceptionCode::kNotSupportedError, "WebSerial not exposed");
  }
  if (config_.require_user_gesture_for_prompts && !ctx.has_transient_user_activation) {
    return ApiResult<SerialPortDescriptor>::Err(DomExceptionCode::kSecurityError, "Must be handling a user gesture");
  }
  return ApiResult<SerialPortDescriptor>::Err(DomExceptionCode::kNotFoundError, "No port selected.");
}

ApiResult<bool> PeripheralGateController::BluetoothGetAvailability(const ExecutionContext& ctx) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!IsApiExposed(PeripheralApi::kWebBluetooth, ctx)) {
    return ApiResult<bool>::Err(DomExceptionCode::kNotSupportedError, "WebBluetooth not exposed");
  }
  if (config_.enforce_permissions_policy && !ctx.permissions_policy.bluetooth_allowed) {
    return ApiResult<bool>::Ok(false);
  }
  return ApiResult<bool>::Ok(ComputeDeterministicBluetoothAvailability(config_));
}

ApiResult<std::vector<BluetoothDeviceDescriptor>> PeripheralGateController::BluetoothGetDevices(const ExecutionContext& ctx) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!IsApiExposed(PeripheralApi::kWebBluetooth, ctx)) {
    return ApiResult<std::vector<BluetoothDeviceDescriptor>>::Err(DomExceptionCode::kNotSupportedError, "WebBluetooth not exposed");
  }
  std::vector<BluetoothDeviceDescriptor> out;
  if (config_.policy == GatePolicy::kVirtualAllowlistOnly) {
    for (const auto& entry : virtual_bluetooth_) {
      if (!entry.origin.empty() && entry.origin == ctx.origin) {
        out.push_back(entry.device);
      }
    }
  }
  return ApiResult<std::vector<BluetoothDeviceDescriptor>>::Ok(std::move(out));
}

ApiResult<BluetoothDeviceDescriptor> PeripheralGateController::BluetoothRequestDevice(const ExecutionContext& ctx) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!IsApiExposed(PeripheralApi::kWebBluetooth, ctx)) {
    return ApiResult<BluetoothDeviceDescriptor>::Err(DomExceptionCode::kNotSupportedError, "WebBluetooth not exposed");
  }
  if (config_.require_user_gesture_for_prompts && !ctx.has_transient_user_activation) {
    return ApiResult<BluetoothDeviceDescriptor>::Err(DomExceptionCode::kSecurityError, "Must be handling a user gesture");
  }
  return ApiResult<BluetoothDeviceDescriptor>::Err(DomExceptionCode::kNotFoundError, "User cancelled the requestDevice() chooser.");
}

void PeripheralGateController::RegisterVirtualUsbDevice(std::string origin, const UsbDeviceDescriptor& device) {
  if (origin.empty()) return;
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (virtual_usb_.size() >= kMaxVirtualDevices) return;
  virtual_usb_.push_back(VirtualUsbEntry{std::move(origin), SanitizeUsbDescriptor(device)});
}

void PeripheralGateController::RegisterVirtualBluetoothDevice(std::string origin, const BluetoothDeviceDescriptor& device) {
  if (origin.empty()) return;
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (virtual_bluetooth_.size() >= kMaxVirtualDevices) return;
  virtual_bluetooth_.push_back(VirtualBluetoothEntry{std::move(origin), SanitizeBluetoothDescriptor(device, config_.profile_seed)});
}

void PeripheralGateController::ClearVirtualDevices() {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  virtual_usb_.clear();
  virtual_bluetooth_.clear();
}

}  // namespace prism::peripheral

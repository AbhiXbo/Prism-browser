// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_PERIPHERAL_PRISM_USB_HID_BLUETOOTH_H_
#define PRISM_PERIPHERAL_PRISM_USB_HID_BLUETOOTH_H_

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prism::peripheral {

inline constexpr std::string_view kPrismVersion = "12.0.0";
inline constexpr std::uint32_t kPrismWave = 9;

enum class PeripheralApi : std::uint8_t {
  kWebUsb = 0,
  kWebHid = 1,
  kWebSerial = 2,
  kWebBluetooth = 3,
};

enum class PlatformClass : std::uint8_t {
  kDesktopWindows = 0,
  kDesktopMacOS = 1,
  kDesktopLinux = 2,
  kDesktopChromeOS = 3,
  kMobileAndroid = 4,
  kMobileIOS = 5,
  kTabletIPadOS = 6,
};

enum class EngineProfile : std::uint8_t {
  kChromium = 0,
  kWebKit = 1,
  kGecko = 2,
};

enum class GatePolicy : std::uint8_t {
  kCoherentEmpty = 0,
  kHideAllApis = 1,
  kVirtualAllowlistOnly = 2,
};

enum class BluetoothAvailabilityMode : std::uint8_t {
  kAutoFromPlatform = 0,
  kAlwaysTrue = 1,
  kAlwaysFalse = 2,
  kDeterministicSeeded = 3,
};

enum class DomExceptionCode : std::uint8_t {
  kNone = 0,
  kSecurityError = 1,
  kNotFoundError = 2,
  kNotSupportedError = 3,
  kInvalidStateError = 4,
  kTypeError = 5,
};

struct DomException {
  DomExceptionCode code = DomExceptionCode::kNone;
  std::string message;
  [[nodiscard]] bool ok() const noexcept { return code == DomExceptionCode::kNone; }
};

template <typename T>
struct ApiResult {
  std::optional<T> value;
  DomException error;

  [[nodiscard]] bool ok() const noexcept { return error.ok() && value.has_value(); }

  static ApiResult<T> Ok(T val) {
    ApiResult<T> res;
    res.value = std::move(val);
    return res;
  }

  static ApiResult<T> Err(DomExceptionCode code, std::string msg) {
    ApiResult<T> res;
    res.error.code = code;
    res.error.message = std::move(msg);
    return res;
  }
};

struct PermissionsPolicyState {
  bool usb_allowed = true;
  bool hid_allowed = true;
  bool serial_allowed = true;
  bool bluetooth_allowed = true;
};

struct ExecutionContext {
  std::string origin;
  bool is_secure_context = true;
  bool has_transient_user_activation = false;
  bool is_third_party_iframe = false;
  PermissionsPolicyState permissions_policy;
};

struct NavigatorPeripheralExposure {
  bool usb = false;
  bool hid = false;
  bool serial = false;
  bool bluetooth = false;

  [[nodiscard]] bool operator==(const NavigatorPeripheralExposure&) const noexcept = default;
};

struct PeripheralGateConfig {
  PlatformClass platform = PlatformClass::kDesktopWindows;
  EngineProfile engine = EngineProfile::kChromium;
  GatePolicy policy = GatePolicy::kCoherentEmpty;
  BluetoothAvailabilityMode bluetooth_availability = BluetoothAvailabilityMode::kAutoFromPlatform;
  std::uint64_t profile_seed = 0x505249534D563132ULL;
  bool enforce_permissions_policy = true;
  bool require_user_gesture_for_prompts = true;
  bool block_hardware_events = true;
  bool enforce_secure_context = true;
};

struct UsbDeviceDescriptor {
  std::uint16_t vendor_id = 0;
  std::uint16_t product_id = 0;
  std::uint8_t device_class = 0;
  std::uint8_t device_subclass = 0;
  std::uint8_t device_protocol = 0;
  std::uint8_t usb_version_major = 2;
  std::uint8_t usb_version_minor = 0;
  std::uint8_t usb_version_subminor = 0;
  std::string manufacturer_name;
  std::string product_name;
  std::string serial_number;
};

struct HidCollectionInfo {
  std::uint16_t usage_page = 0;
  std::uint16_t usage = 0;
  std::uint8_t type = 0;
};

struct HidDeviceDescriptor {
  std::uint16_t vendor_id = 0;
  std::uint16_t product_id = 0;
  std::string product_name;
  bool opened = false;
  std::vector<HidCollectionInfo> collections;
};

struct SerialPortDescriptor {
  std::optional<std::uint16_t> usb_vendor_id;
  std::optional<std::uint16_t> usb_product_id;
};

struct BluetoothDeviceDescriptor {
  std::string id;
  std::string name;
  bool gatt_connected = false;
  std::vector<std::string> service_uuids;
};

[[nodiscard]] UsbDeviceDescriptor SanitizeUsbDescriptor(const UsbDeviceDescriptor& raw);
[[nodiscard]] HidDeviceDescriptor SanitizeHidDescriptor(const HidDeviceDescriptor& raw);
[[nodiscard]] SerialPortDescriptor SanitizeSerialDescriptor(const SerialPortDescriptor& raw);
[[nodiscard]] BluetoothDeviceDescriptor SanitizeBluetoothDescriptor(const BluetoothDeviceDescriptor& raw, std::uint64_t profile_seed);
[[nodiscard]] std::string DeriveOpaqueBluetoothDeviceId(std::uint64_t profile_seed, std::string_view origin, std::string_view logical_key);

[[nodiscard]] constexpr bool IsMobilePlatform(PlatformClass platform) noexcept {
  return platform == PlatformClass::kMobileAndroid ||
         platform == PlatformClass::kMobileIOS ||
         platform == PlatformClass::kTabletIPadOS;
}

[[nodiscard]] std::string_view DomExceptionName(DomExceptionCode code) noexcept;

[[nodiscard]] bool IsPeripheralApiBlockedByDefault(const std::string& api_name);
[[nodiscard]] bool ShouldSuppressBluetoothDiscovery(bool profile_isolated) noexcept;

class PeripheralGateController {
 public:
  explicit PeripheralGateController(PeripheralGateConfig config = {});

  void UpdateConfig(const PeripheralGateConfig& config);
  [[nodiscard]] PeripheralGateConfig GetConfig() const;
  [[nodiscard]] NavigatorPeripheralExposure GetNavigatorExposure(const ExecutionContext& ctx) const;
  [[nodiscard]] bool IsApiExposed(PeripheralApi api, const ExecutionContext& ctx) const;
  [[nodiscard]] bool ShouldDispatchHardwareEvent(PeripheralApi api, const ExecutionContext& ctx) const;

  [[nodiscard]] ApiResult<std::vector<UsbDeviceDescriptor>> UsbGetDevices(const ExecutionContext& ctx) const;
  [[nodiscard]] ApiResult<UsbDeviceDescriptor> UsbRequestDevice(const ExecutionContext& ctx) const;
  [[nodiscard]] ApiResult<std::vector<HidDeviceDescriptor>> HidGetDevices(const ExecutionContext& ctx) const;
  [[nodiscard]] ApiResult<std::vector<HidDeviceDescriptor>> HidRequestDevice(const ExecutionContext& ctx) const;
  [[nodiscard]] ApiResult<std::vector<SerialPortDescriptor>> SerialGetPorts(const ExecutionContext& ctx) const;
  [[nodiscard]] ApiResult<SerialPortDescriptor> SerialRequestPort(const ExecutionContext& ctx) const;
  [[nodiscard]] ApiResult<bool> BluetoothGetAvailability(const ExecutionContext& ctx) const;
  [[nodiscard]] ApiResult<std::vector<BluetoothDeviceDescriptor>> BluetoothGetDevices(const ExecutionContext& ctx) const;
  [[nodiscard]] ApiResult<BluetoothDeviceDescriptor> BluetoothRequestDevice(const ExecutionContext& ctx) const;

  void RegisterVirtualUsbDevice(std::string origin, const UsbDeviceDescriptor& device);
  void RegisterVirtualBluetoothDevice(std::string origin, const BluetoothDeviceDescriptor& device);
  void ClearVirtualDevices();

 private:
  struct VirtualUsbEntry { std::string origin; UsbDeviceDescriptor device; };
  struct VirtualBluetoothEntry { std::string origin; BluetoothDeviceDescriptor device; };

  [[nodiscard]] static NavigatorPeripheralExposure ComputeBaseExposure(PlatformClass platform, EngineProfile engine) noexcept;
  [[nodiscard]] static bool IsPermissionsPolicyAllowed(PeripheralApi api, const PermissionsPolicyState& policy) noexcept;
  [[nodiscard]] static bool ComputeDeterministicBluetoothAvailability(const PeripheralGateConfig& cfg) noexcept;

  mutable std::recursive_mutex mutex_;
  PeripheralGateConfig config_;
  std::vector<VirtualUsbEntry> virtual_usb_;
  std::vector<VirtualBluetoothEntry> virtual_bluetooth_;
};

}  // namespace prism::peripheral

#endif  // PRISM_PERIPHERAL_PRISM_USB_HID_BLUETOOTH_H_

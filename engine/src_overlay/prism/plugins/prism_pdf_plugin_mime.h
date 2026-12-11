// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef ENGINE_SRC_OVERLAY_PRISM_PLUGINS_PRISM_PDF_PLUGIN_MIME_H_
#define ENGINE_SRC_OVERLAY_PRISM_PLUGINS_PRISM_PDF_PLUGIN_MIME_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace prism::plugins {

inline constexpr std::uint32_t kMinChromiumMilestone = 144U;
inline constexpr std::uint32_t kMaxChromiumMilestone = 158U;

inline constexpr std::size_t kStandardPdfPluginCount = 5U;
inline constexpr std::size_t kStandardPdfMimeTypeCount = 2U;

inline constexpr std::string_view kPdfDescription = "Portable Document Format";
inline constexpr std::string_view kPdfFilename = "internal-pdf-viewer";
inline constexpr std::string_view kPdfSuffixes = "pdf";

inline constexpr std::array<std::string_view, kStandardPdfPluginCount>
    kStandardPdfPluginNames = {
        "PDF Viewer",
        "Chrome PDF Viewer",
        "Chromium PDF Viewer",
        "Microsoft Edge PDF Viewer",
        "WebKit built-in PDF",
};

inline constexpr std::array<std::string_view, kStandardPdfMimeTypeCount>
    kStandardPdfMimeTypes = {
        "application/pdf",
        "text/pdf",
};

enum class OperatingSystem : std::uint8_t {
  kWindows = 0,
  kMacOS = 1,
  kLinux = 2,
  kChromeOS = 3,
  kAndroid = 4,
  kIOS = 5,
};

enum class FormFactor : std::uint8_t {
  kDesktop = 0,
  kMobile = 1,
  kTablet = 2,
};

struct PdfPluginConfig {
  std::uint32_t chromium_milestone = 150U;
  OperatingSystem os = OperatingSystem::kWindows;
  FormFactor form_factor = FormFactor::kDesktop;
  bool always_open_pdf_externally = false;
  bool pdf_viewer_extension_available = true;
};

struct MimeTypeEntry {
  std::string_view type;
  std::string_view description;
  std::string_view suffixes;
  std::string_view enabled_plugin_name;
  std::size_t enabled_plugin_index = 0U;

  [[nodiscard]] constexpr bool operator==(
      const MimeTypeEntry&) const noexcept = default;
};

struct PluginEntry {
  std::string_view name;
  std::string_view description;
  std::string_view filename;
  std::array<MimeTypeEntry, kStandardPdfMimeTypeCount> mime_types{};

  [[nodiscard]] constexpr std::size_t length() const noexcept {
    return mime_types.size();
  }

  [[nodiscard]] constexpr const MimeTypeEntry* item(
      std::size_t index) const noexcept {
    return index < mime_types.size() ? &mime_types[index] : nullptr;
  }

  [[nodiscard]] constexpr const MimeTypeEntry* named_item(
      std::string_view type) const noexcept {
    for (const auto& entry : mime_types) {
      if (entry.type == type) {
        return &entry;
      }
    }
    return nullptr;
  }

  [[nodiscard]] constexpr bool has_mime_type(
      std::string_view type) const noexcept {
    return named_item(type) != nullptr;
  }

  [[nodiscard]] constexpr bool operator==(
      const PluginEntry&) const noexcept = default;
};

class PluginArray {
 public:
  constexpr PluginArray() noexcept = default;

  [[nodiscard]] constexpr std::size_t length() const noexcept {
    return active_count_;
  }

  [[nodiscard]] constexpr bool empty() const noexcept {
    return active_count_ == 0U;
  }

  [[nodiscard]] constexpr const PluginEntry* item(
      std::size_t index) const noexcept {
    return index < active_count_ ? &storage_[index] : nullptr;
  }

  [[nodiscard]] const PluginEntry* named_item(
      std::string_view name) const noexcept;

  [[nodiscard]] bool contains(std::string_view name) const noexcept {
    return named_item(name) != nullptr;
  }

  [[nodiscard]] constexpr std::span<const PluginEntry> entries() const noexcept {
    return std::span<const PluginEntry>(storage_.data(), active_count_);
  }

  constexpr void refresh(bool /*reload_documents*/ = false) const noexcept {}

  void populate_standard_pdf_plugins() noexcept;
  constexpr void clear() noexcept { active_count_ = 0U; }

 private:
  std::array<PluginEntry, kStandardPdfPluginCount> storage_{};
  std::size_t active_count_ = 0U;
};

class MimeTypeArray {
 public:
  constexpr MimeTypeArray() noexcept = default;

  [[nodiscard]] constexpr std::size_t length() const noexcept {
    return active_count_;
  }

  [[nodiscard]] constexpr bool empty() const noexcept {
    return active_count_ == 0U;
  }

  [[nodiscard]] constexpr const MimeTypeEntry* item(
      std::size_t index) const noexcept {
    return index < active_count_ ? &storage_[index] : nullptr;
  }

  [[nodiscard]] const MimeTypeEntry* named_item(
      std::string_view type) const noexcept;

  [[nodiscard]] bool contains(std::string_view type) const noexcept {
    return named_item(type) != nullptr;
  }

  [[nodiscard]] constexpr std::span<const MimeTypeEntry> entries()
      const noexcept {
    return std::span<const MimeTypeEntry>(storage_.data(), active_count_);
  }

  void populate_standard_pdf_mime_types() noexcept;
  constexpr void clear() noexcept { active_count_ = 0U; }

 private:
  std::array<MimeTypeEntry, kStandardPdfMimeTypeCount> storage_{};
  std::size_t active_count_ = 0U;
};

class PrismPdfPluginMime {
 public:
  explicit PrismPdfPluginMime(const PdfPluginConfig& config = {}) noexcept;

  [[nodiscard]] static constexpr bool is_mobile_os(
      OperatingSystem os) noexcept {
    return os == OperatingSystem::kAndroid || os == OperatingSystem::kIOS;
  }

  [[nodiscard]] static constexpr bool is_supported_milestone(
      std::uint32_t milestone) noexcept {
    return milestone >= kMinChromiumMilestone &&
           milestone <= kMaxChromiumMilestone;
  }

  [[nodiscard]] static constexpr bool compute_pdf_viewer_enabled(
      const PdfPluginConfig& config) noexcept {
    if (is_mobile_os(config.os) || config.form_factor == FormFactor::kMobile) {
      return false;
    }
    return config.pdf_viewer_extension_available &&
           !config.always_open_pdf_externally;
  }

  void reconfigure(const PdfPluginConfig& config) noexcept;

  [[nodiscard]] constexpr bool pdf_viewer_enabled() const noexcept {
    return pdf_viewer_enabled_;
  }

  [[nodiscard]] constexpr const PluginArray& plugins() const noexcept {
    return plugins_;
  }

  [[nodiscard]] constexpr const MimeTypeArray& mime_types() const noexcept {
    return mime_types_;
  }

  [[nodiscard]] constexpr const PdfPluginConfig& config() const noexcept {
    return config_;
  }

  [[nodiscard]] bool verify_coherence() const noexcept;
  [[nodiscard]] std::string to_json_snapshot() const;

 private:
  PdfPluginConfig config_{};
  bool pdf_viewer_enabled_ = false;
  PluginArray plugins_{};
  MimeTypeArray mime_types_{};
};

}  // namespace prism::plugins

#endif  // ENGINE_SRC_OVERLAY_PRISM_PLUGINS_PRISM_PDF_PLUGIN_MIME_H_

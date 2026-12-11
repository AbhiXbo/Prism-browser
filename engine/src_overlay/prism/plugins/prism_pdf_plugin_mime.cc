// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_pdf_plugin_mime.h"

#include <string>

namespace prism::plugins {

namespace {

void append_json_escaped(std::string& out, std::string_view value) {
  static constexpr char kHex[] = "0123456789abcdef";
  out.push_back('"');
  for (const char ch : value) {
    const auto uch = static_cast<unsigned char>(ch);
    switch (uch) {
      case '"':
        out.append("\\\"");
        break;
      case '\\':
        out.append("\\\\");
        break;
      case '\b':
        out.append("\\b");
        break;
      case '\f':
        out.append("\\f");
        break;
      case '\n':
        out.append("\\n");
        break;
      case '\r':
        out.append("\\r");
        break;
      case '\t':
        out.append("\\t");
        break;
      default:
        if (uch < 0x20U) {
          out.append("\\u00");
          out.push_back(kHex[(uch >> 4U) & 0x0FU]);
          out.push_back(kHex[uch & 0x0FU]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

constexpr std::string_view os_to_string(OperatingSystem os) noexcept {
  switch (os) {
    case OperatingSystem::kWindows:
      return "windows";
    case OperatingSystem::kMacOS:
      return "macos";
    case OperatingSystem::kLinux:
      return "linux";
    case OperatingSystem::kChromeOS:
      return "chromeos";
    case OperatingSystem::kAndroid:
      return "android";
    case OperatingSystem::kIOS:
      return "ios";
  }
  return "unknown";
}

constexpr std::string_view form_factor_to_string(FormFactor ff) noexcept {
  switch (ff) {
    case FormFactor::kDesktop:
      return "desktop";
    case FormFactor::kMobile:
      return "mobile";
    case FormFactor::kTablet:
      return "tablet";
  }
  return "unknown";
}

}  // namespace

const PluginEntry* PluginArray::named_item(
    std::string_view name) const noexcept {
  for (std::size_t i = 0U; i < active_count_; ++i) {
    if (storage_[i].name == name) {
      return &storage_[i];
    }
  }
  return nullptr;
}

void PluginArray::populate_standard_pdf_plugins() noexcept {
  for (std::size_t i = 0U; i < kStandardPdfPluginCount; ++i) {
    const std::string_view plugin_name = kStandardPdfPluginNames[i];
    PluginEntry& plugin = storage_[i];
    plugin.name = plugin_name;
    plugin.description = kPdfDescription;
    plugin.filename = kPdfFilename;
    for (std::size_t m = 0U; m < kStandardPdfMimeTypeCount; ++m) {
      plugin.mime_types[m] = MimeTypeEntry{
          .type = kStandardPdfMimeTypes[m],
          .description = kPdfDescription,
          .suffixes = kPdfSuffixes,
          .enabled_plugin_name = plugin_name,
          .enabled_plugin_index = i,
      };
    }
  }
  active_count_ = kStandardPdfPluginCount;
}

const MimeTypeEntry* MimeTypeArray::named_item(
    std::string_view type) const noexcept {
  for (std::size_t i = 0U; i < active_count_; ++i) {
    if (storage_[i].type == type) {
      return &storage_[i];
    }
  }
  return nullptr;
}

void MimeTypeArray::populate_standard_pdf_mime_types() noexcept {
  constexpr std::size_t kPrimaryPluginIndex = 0U;
  constexpr std::string_view kPrimaryPluginName =
      kStandardPdfPluginNames[kPrimaryPluginIndex];

  for (std::size_t m = 0U; m < kStandardPdfMimeTypeCount; ++m) {
    storage_[m] = MimeTypeEntry{
        .type = kStandardPdfMimeTypes[m],
        .description = kPdfDescription,
        .suffixes = kPdfSuffixes,
        .enabled_plugin_name = kPrimaryPluginName,
        .enabled_plugin_index = kPrimaryPluginIndex,
    };
  }
  active_count_ = kStandardPdfMimeTypeCount;
}

PrismPdfPluginMime::PrismPdfPluginMime(const PdfPluginConfig& config) noexcept {
  reconfigure(config);
}

void PrismPdfPluginMime::reconfigure(const PdfPluginConfig& config) noexcept {
  config_ = config;
  pdf_viewer_enabled_ = compute_pdf_viewer_enabled(config_);

  if (pdf_viewer_enabled_) {
    plugins_.populate_standard_pdf_plugins();
    mime_types_.populate_standard_pdf_mime_types();
  } else {
    plugins_.clear();
    mime_types_.clear();
  }
}

bool PrismPdfPluginMime::verify_coherence() const noexcept {
  if (!is_supported_milestone(config_.chromium_milestone)) {
    return false;
  }
  if (os_to_string(config_.os) == "unknown" ||
      form_factor_to_string(config_.form_factor) == "unknown") {
    return false;
  }

  const bool expected_enabled = compute_pdf_viewer_enabled(config_);
  if (pdf_viewer_enabled_ != expected_enabled) {
    return false;
  }

  if (is_mobile_os(config_.os) || config_.form_factor == FormFactor::kMobile) {
    return !pdf_viewer_enabled_ && plugins_.empty() && mime_types_.empty();
  }

  if (!pdf_viewer_enabled_) {
    return plugins_.empty() && mime_types_.empty();
  }

  if (plugins_.length() != kStandardPdfPluginCount ||
      mime_types_.length() != kStandardPdfMimeTypeCount) {
    return false;
  }

  for (std::size_t i = 0U; i < kStandardPdfPluginCount; ++i) {
    const PluginEntry* plugin = plugins_.item(i);
    if (plugin == nullptr || plugin->name != kStandardPdfPluginNames[i] ||
        plugin->description != kPdfDescription ||
        plugin->filename != kPdfFilename ||
        plugin->length() != kStandardPdfMimeTypeCount) {
      return false;
    }

    for (std::size_t m = 0U; m < kStandardPdfMimeTypeCount; ++m) {
      const MimeTypeEntry* mime = plugin->item(m);
      if (mime == nullptr || mime->type != kStandardPdfMimeTypes[m] ||
          mime->description != kPdfDescription ||
          mime->suffixes != kPdfSuffixes ||
          mime->enabled_plugin_name != plugin->name ||
          mime->enabled_plugin_index != i) {
        return false;
      }
    }
  }

  for (std::size_t m = 0U; m < kStandardPdfMimeTypeCount; ++m) {
    const MimeTypeEntry* mime = mime_types_.item(m);
    if (mime == nullptr || mime->type != kStandardPdfMimeTypes[m] ||
        mime->description != kPdfDescription ||
        mime->suffixes != kPdfSuffixes ||
        mime->enabled_plugin_name != kStandardPdfPluginNames[0] ||
        mime->enabled_plugin_index != 0U) {
      return false;
    }
  }

  return true;
}

std::string PrismPdfPluginMime::to_json_snapshot() const {
  std::string out;
  out.reserve(1024U);

  out.append("{\"chromiumMilestone\":");
  out.append(std::to_string(config_.chromium_milestone));
  out.append(",\"os\":");
  append_json_escaped(out, os_to_string(config_.os));
  out.append(",\"formFactor\":");
  append_json_escaped(out, form_factor_to_string(config_.form_factor));
  out.append(",\"pdfViewerEnabled\":");
  out.append(pdf_viewer_enabled_ ? "true" : "false");

  out.append(",\"plugins\":[");
  const auto plugin_span = plugins_.entries();
  for (std::size_t i = 0U; i < plugin_span.size(); ++i) {
    if (i > 0U) {
      out.push_back(',');
    }
    const PluginEntry& p = plugin_span[i];
    out.append("{\"name\":");
    append_json_escaped(out, p.name);
    out.append(",\"description\":");
    append_json_escaped(out, p.description);
    out.append(",\"filename\":");
    append_json_escaped(out, p.filename);
    out.append(",\"length\":");
    out.append(std::to_string(p.length()));
    out.append(",\"mimeTypes\":[");
    for (std::size_t m = 0U; m < p.mime_types.size(); ++m) {
      if (m > 0U) {
        out.push_back(',');
      }
      const MimeTypeEntry& mt = p.mime_types[m];
      out.append("{\"type\":");
      append_json_escaped(out, mt.type);
      out.append(",\"description\":");
      append_json_escaped(out, mt.description);
      out.append(",\"suffixes\":");
      append_json_escaped(out, mt.suffixes);
      out.append(",\"enabledPlugin\":");
      append_json_escaped(out, mt.enabled_plugin_name);
      out.push_back('}');
    }
    out.append("]}");
  }
  out.append("]");

  out.append(",\"mimeTypes\":[");
  const auto mime_span = mime_types_.entries();
  for (std::size_t m = 0U; m < mime_span.size(); ++m) {
    if (m > 0U) {
      out.push_back(',');
    }
    const MimeTypeEntry& mt = mime_span[m];
    out.append("{\"type\":");
    append_json_escaped(out, mt.type);
    out.append(",\"description\":");
    append_json_escaped(out, mt.description);
    out.append(",\"suffixes\":");
    append_json_escaped(out, mt.suffixes);
    out.append(",\"enabledPlugin\":");
    append_json_escaped(out, mt.enabled_plugin_name);
    out.push_back('}');
  }
  out.append("]}");

  return out;
}

}  // namespace prism::plugins

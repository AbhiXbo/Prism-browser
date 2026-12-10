// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Proxy URL Validator and Anchor Stats Aggregator

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "anchor_stats.h"
#include "proxy_validator.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

void TestValidateProxyUrl() {
  const prismd::ProxyValidationResult socks5 =
      prismd::ValidateProxyUrl("socks5://alice:secret@proxy.example.net:1080");
  Require(socks5.valid, "socks5 URL with auth should be valid");
  Require(socks5.scheme == "socks5", "socks5 scheme mismatch");
  Require(socks5.host == "proxy.example.net", "socks5 host mismatch");
  Require(socks5.port == 1080, "socks5 port should be 1080");
  Require(socks5.has_auth, "socks5 URL should report has_auth == true");

  const prismd::ProxyValidationResult http =
      prismd::ValidateProxyUrl("http://proxy.local:8080");
  Require(http.valid, "http URL without auth should be valid");
  Require(http.scheme == "http", "http scheme mismatch");
  Require(http.host == "proxy.local", "http host mismatch");
  Require(http.port == 8080, "http port should be 8080");
  Require(!http.has_auth, "http URL should report has_auth == false");

  const prismd::ProxyValidationResult invalid =
      prismd::ValidateProxyUrl("ftp://bad:99999");
  Require(!invalid.valid, "ftp URL with invalid port should be invalid");
}

void TestSummarizeAnchors() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {
          .anchor_id = "anchor-win-01",
          .os_family = "windows",
          .gpu_renderer = "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 Direct3D11)",
          .timezone = "America/New_York",
      },
      {
          .anchor_id = "anchor-win-02",
          .os_family = "windows",
          .gpu_renderer = "ANGLE (Intel, Intel(R) Iris(R) Xe Graphics Direct3D11)",
          .timezone = "Europe/London",
      },
      {
          .anchor_id = "anchor-mac-01",
          .os_family = "macos",
          .gpu_renderer = "ANGLE (Apple, Apple M3 Pro, OpenGL 4.1)",
          .timezone = "America/New_York",
      },
  };

  prismd::AnchorStats stats = prismd::SummarizeAnchors(anchors);
  Require(stats.total_anchors == 3, "total_anchors should be 3");
  Require(stats.by_os_family["windows"] == 2, "by_os_family[windows] should be 2");
  Require(stats.by_os_family["macos"] == 1, "by_os_family[macos] should be 1");
  Require(stats.unique_timezones == 2, "unique_timezones should be 2");
}

}  // namespace

int main() {
  TestValidateProxyUrl();
  TestSummarizeAnchors();
  std::cout << R"({"suite":"prismd_proxy_and_anchor_stats","status":"PASS"})"
            << "\n";
  return 0;
}

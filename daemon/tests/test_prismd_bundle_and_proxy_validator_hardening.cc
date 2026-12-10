// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Unit Tests for ProfileBundle and ProxyValidator Hardening

#include "crypto_vault.h"
#include "profile_bundle.h"
#include "profile_store.h"
#include "profile_tags.h"
#include "proxy_validator.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

std::vector<std::string> TraversalAndUnsafeProfileIds() {
  return {
      "",
      ".",
      "..",
      "../etc",
      "..\\etc",
      "prof..01",
      "a/b",
      "a\\b",
      "/etc/passwd",
      "C:\\Windows\\System32",
      "prof\r01",
      "prof\n01",
      "prof\r\n01",
      "prof\t01",
      std::string("prof\x01" "01", 7),
      std::string("prof\x1f" "01", 7),
      std::string("prof\x7f" "01", 7),
      std::string("prof\0" "01", 7),
      std::string("\0", 1),
  };
}

void TestProfileBundleValidRoundTrip() {
  prismd::ProfileRecord profile;
  profile.id = "prof-01";
  profile.name = "Alpha \"Ops\" \\ Team\nLine2\tTabbed";
  profile.anchor_id = "windows-11-rtx3060";
  profile.engine_flavor = "chromium";
  profile.created_at = "2026-12-08T12:00:00Z";

  prismd::ProfileMeta meta;
  meta.profile_id = "prof-01";
  meta.group_name = "Ops";
  meta.tags_csv = "prod,us-east";
  meta.notes = std::string("Quote \" \\ \r\n\t\b\f and ctrl ") +
               std::string(1, '\x01');

  // Build with metadata and verify deterministic serialization + SHA-256 +
  // round-trip payload validation.
  const prismd::ProfileBundle first = prismd::BuildProfileBundle(profile, meta);
  const prismd::ProfileBundle second =
      prismd::BuildProfileBundle(profile, meta);

  PRISM_REQUIRE(first.ok);
  PRISM_REQUIRE(first.error.empty());
  PRISM_REQUIRE(prismd::IsValidBundleProfileId(profile.id));
  PRISM_REQUIRE(prismd::IsValidBundlePayloadSize(first.json_payload));
  PRISM_REQUIRE(first.sha256.size() == 64);
  PRISM_REQUIRE(first.sha256 == prismd::Sha256Hex(first.json_payload));
  PRISM_REQUIRE(first.json_payload == second.json_payload);
  PRISM_REQUIRE(first.sha256 == second.sha256);

  PRISM_REQUIRE(first.json_payload.find("\"id\":\"prof-01\"") !=
                std::string::npos);
  PRISM_REQUIRE(first.json_payload.find("\"anchor_id\":\"windows-11-rtx3060\"") !=
                std::string::npos);
  PRISM_REQUIRE(first.json_payload.find("\"engine_flavor\":\"chromium\"") !=
                std::string::npos);
  PRISM_REQUIRE(first.json_payload.find("\"group_name\":\"Ops\"") !=
                std::string::npos);
  PRISM_REQUIRE(first.json_payload.find("\"tags_csv\":\"prod,us-east\"") !=
                std::string::npos);
  PRISM_REQUIRE(first.json_payload.find("\\u0001") != std::string::npos);

  const prismd::ProfileBundleValidationResult valid_with_meta =
      prismd::ValidateProfileBundlePayload(first.json_payload);
  PRISM_REQUIRE(valid_with_meta.ok);
  PRISM_REQUIRE(valid_with_meta.error.empty());

  // Build without metadata (std::nullopt) and verify round-trip validation.
  const prismd::ProfileBundle without_meta =
      prismd::BuildProfileBundle(profile, std::nullopt);
  PRISM_REQUIRE(without_meta.ok);
  PRISM_REQUIRE(without_meta.error.empty());
  PRISM_REQUIRE(without_meta.sha256 ==
                prismd::Sha256Hex(without_meta.json_payload));
  PRISM_REQUIRE(without_meta.sha256 != first.sha256);
  PRISM_REQUIRE(without_meta.json_payload.find("\"group_name\":\"\"") !=
                std::string::npos);
  PRISM_REQUIRE(without_meta.json_payload.find("\"tags_csv\":\"\"") !=
                std::string::npos);
  PRISM_REQUIRE(without_meta.json_payload.find("\"notes\":\"\"") !=
                std::string::npos);

  const prismd::ProfileBundleValidationResult valid_without_meta =
      prismd::ValidateProfileBundlePayload(without_meta.json_payload);
  PRISM_REQUIRE(valid_without_meta.ok);
  PRISM_REQUIRE(valid_without_meta.error.empty());

  // Exact maximum profile ID length boundary (4096 bytes) succeeds.
  prismd::ProfileRecord max_id_profile = profile;
  max_id_profile.id = std::string(prismd::kMaxBundleProfileIdBytes, 'a');
  PRISM_REQUIRE(prismd::IsValidBundleProfileId(max_id_profile.id));
  const prismd::ProfileBundle max_id_bundle =
      prismd::BuildProfileBundle(max_id_profile, std::nullopt);
  PRISM_REQUIRE(max_id_bundle.ok);
  PRISM_REQUIRE(
      prismd::ValidateProfileBundlePayload(max_id_bundle.json_payload).ok);

  // Formatted JSON with surrounding whitespace and nested non-id values passes.
  const auto pretty_valid = prismd::ValidateProfileBundlePayload(
      " \n\t { \"meta\": {\"nested\": [1, true, null, \"ok\"]}, "
      "\"id\": \"profile.v1_ok\" } \r\n");
  PRISM_REQUIRE(pretty_valid.ok);
  PRISM_REQUIRE(pretty_valid.error.empty());
}

void TestProfileBundleEmptyAndCorruptedRejection() {
  // Empty payload and whitespace-only payloads rejected.
  PRISM_REQUIRE(!prismd::IsValidBundlePayloadSize(""));
  {
    const auto res = prismd::ValidateProfileBundlePayload("");
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(!res.error.empty());
  }

  const std::vector<std::string> empty_or_corrupted_payloads = {
      " ",
      "   \t\r\n  ",
      "{}",
      "{   }",
      "{\"id\":\"\"}",
      "[]",
      "\"just-a-string\"",
      "12345",
      "null",
      "{",
      "}",
      "{\"id\":\"prof-01\"",
      "{id:\"prof-01\"}",
      "{\"id\" \"prof-01\"}",
      "{\"id\":\"prof-01\" \"name\":\"missing-comma\"}",
      "{\"name\":\"Alpha\",\"engine_flavor\":\"chromium\"}",
      "{\"id\":123}",
      "{\"id\":true}",
      "{\"id\":null}",
      "{\"id\":[]}",
      "{\"id\":{}}",
      "{\"id\":\"prof-01\",\"extra\":}",
      "{\"id\":\"prof-01\",\"extra\":{\"unclosed\":[1,2}",
      "{\"id\":\"prof-01\"} trailing",
      // Malformed string escapes
      "{\"id\":\"prof\\x01\"}",
      "{\"id\":\"prof\\u123\"}",
      "{\"id\":\"prof\\uZZZZ\"}",
      "{\"id\":\"prof\\",
      // Unescaped control characters inside JSON string / payload
      "{\"id\":\"prof\n01\"}",
      "{\"id\":\"prof\r01\"}",
      "{\"id\":\"prof\t01\"}",
      std::string("{\"id\":\"prof\x01" "01\"}", 16),
      std::string("{\"id\":\"prof\x1f" "01\"}", 16),
      std::string("{\"id\":\"prof\x7f" "01\"}", 16),
      std::string("{\"id\":\"prof\0" "01\"}", 16),
      std::string("{\"id\":\"prof-01\"}\x01", 17),
      std::string("{\"id\":\"prof-01\"}\x7f", 17),
      std::string("{\"id\":\"prof-01\"}\0", 17),
  };

  for (const auto& payload : empty_or_corrupted_payloads) {
    const auto res = prismd::ValidateProfileBundlePayload(payload);
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(!res.error.empty());
  }

  // Empty profile.id rejected on BuildProfileBundle.
  {
    prismd::ProfileRecord empty_id;
    empty_id.id = "";
    empty_id.name = "Empty";
    const auto built = prismd::BuildProfileBundle(empty_id, std::nullopt);
    PRISM_REQUIRE(!built.ok);
    PRISM_REQUIRE(!built.error.empty());
    PRISM_REQUIRE(built.json_payload.empty());
    PRISM_REQUIRE(built.sha256.empty());
  }

  // Oversized profile ID (> 4096 bytes) rejected everywhere.
  {
    const std::string over_id(prismd::kMaxBundleProfileIdBytes + 1, 'b');
    PRISM_REQUIRE(!prismd::IsValidBundleProfileId(over_id));

    prismd::ProfileRecord over_profile;
    over_profile.id = over_id;
    const auto built = prismd::BuildProfileBundle(over_profile, std::nullopt);
    PRISM_REQUIRE(!built.ok);
    PRISM_REQUIRE(!built.error.empty());

    const std::string over_id_json = "{\"id\":\"" + over_id + "\"}";
    const auto validated = prismd::ValidateProfileBundlePayload(over_id_json);
    PRISM_REQUIRE(!validated.ok);
    PRISM_REQUIRE(!validated.error.empty());
  }

  // Oversized payload (> 64 MiB) rejected by size helper, validator, and builder.
  {
    const std::string over_payload(prismd::kMaxProfileBundlePayloadBytes + 1,
                                   'x');
    PRISM_REQUIRE(!prismd::IsValidBundlePayloadSize(over_payload));
    const auto validated = prismd::ValidateProfileBundlePayload(over_payload);
    PRISM_REQUIRE(!validated.ok);
    PRISM_REQUIRE(!validated.error.empty());

    prismd::ProfileRecord huge_profile;
    huge_profile.id = "prof-huge";
    huge_profile.name = over_payload;
    const auto built = prismd::BuildProfileBundle(huge_profile, std::nullopt);
    PRISM_REQUIRE(!built.ok);
    PRISM_REQUIRE(!built.error.empty());
    PRISM_REQUIRE(built.json_payload.empty());
    PRISM_REQUIRE(built.sha256.empty());
  }
}

void TestProfileBundleTraversalRejection() {
  for (const auto& bad_id : TraversalAndUnsafeProfileIds()) {
    PRISM_REQUIRE(!prismd::IsValidBundleProfileId(bad_id));

    // Reject traversal/unsafe profile.id on BuildProfileBundle.
    prismd::ProfileRecord bad_profile;
    bad_profile.id = bad_id;
    bad_profile.name = "Traversal Test";
    const auto built_bad_profile =
        prismd::BuildProfileBundle(bad_profile, std::nullopt);
    PRISM_REQUIRE(!built_bad_profile.ok);
    PRISM_REQUIRE(!built_bad_profile.error.empty());
    PRISM_REQUIRE(built_bad_profile.json_payload.empty());
    PRISM_REQUIRE(built_bad_profile.sha256.empty());

    // Reject traversal/unsafe meta->profile_id when non-empty.
    if (!bad_id.empty()) {
      prismd::ProfileRecord good_profile;
      good_profile.id = "prof-valid";
      prismd::ProfileMeta bad_meta;
      bad_meta.profile_id = bad_id;
      const auto built_bad_meta =
          prismd::BuildProfileBundle(good_profile, bad_meta);
      PRISM_REQUIRE(!built_bad_meta.ok);
      PRISM_REQUIRE(!built_bad_meta.error.empty());
      PRISM_REQUIRE(built_bad_meta.json_payload.empty());
      PRISM_REQUIRE(built_bad_meta.sha256.empty());
    }
  }

  // Raw and JSON-escaped traversal / separator / control-char IDs rejected by
  // ValidateProfileBundlePayload.
  const std::vector<std::string> traversal_json_payloads = {
      "{\"id\":\".\"}",
      "{\"id\":\"..\"}",
      "{\"id\":\"../etc/passwd\"}",
      "{\"id\":\"..\\\\windows\\\\system32\"}",
      "{\"id\":\"prof..escape\"}",
      "{\"id\":\"a/b\"}",
      "{\"id\":\"a\\\\b\"}",
      "{\"id\":\"/etc/passwd\"}",
      // Escaped slash, dots, and control chars decoded during JSON parsing
      "{\"id\":\"..\\/etc\"}",
      "{\"id\":\"prof\\u002e\\u002e01\"}",
      "{\"id\":\"prof\\u002f01\"}",
      "{\"id\":\"prof\\u005c01\"}",
      "{\"id\":\"prof\\r01\"}",
      "{\"id\":\"prof\\n01\"}",
      "{\"id\":\"prof\\t01\"}",
      "{\"id\":\"prof\\u000001\"}",
      "{\"id\":\"prof\\u001f01\"}",
      "{\"id\":\"prof\\u007f01\"}",
  };

  for (const auto& payload : traversal_json_payloads) {
    const auto res = prismd::ValidateProfileBundlePayload(payload);
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(!res.error.empty());
  }
}

void TestProxyValidatorValidAcceptance() {
  {
    const auto res = prismd::ValidateProxyUrl("http://proxy.example.com:8080");
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.scheme == "http");
    PRISM_REQUIRE(res.host == "proxy.example.com");
    PRISM_REQUIRE(res.port == 8080);
    PRISM_REQUIRE(!res.has_auth);
    PRISM_REQUIRE(res.error.empty());
  }

  {
    const auto res =
        prismd::ValidateProxyUrl("HTTPS://secure.proxy.net:443/");
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.scheme == "https");
    PRISM_REQUIRE(res.host == "secure.proxy.net");
    PRISM_REQUIRE(res.port == 443);
    PRISM_REQUIRE(!res.has_auth);
    PRISM_REQUIRE(res.error.empty());
  }

  {
    const auto res = prismd::ValidateProxyUrl("SOCKS5://127.0.0.1:1080");
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.scheme == "socks5");
    PRISM_REQUIRE(res.host == "127.0.0.1");
    PRISM_REQUIRE(res.port == 1080);
    PRISM_REQUIRE(!res.has_auth);
    PRISM_REQUIRE(res.error.empty());
  }

  // Credentials (including '@' and ':' inside password and empty password).
  {
    const auto res = prismd::ValidateProxyUrl(
        "http://alice:s3cr3t@proxy.example.com:3128");
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.scheme == "http");
    PRISM_REQUIRE(res.host == "proxy.example.com");
    PRISM_REQUIRE(res.port == 3128);
    PRISM_REQUIRE(res.has_auth);
    PRISM_REQUIRE(res.error.empty());
  }
  {
    const auto res = prismd::ValidateProxyUrl(
        "socks5://alice:p@ss:word@proxy.example.com:1080");
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.host == "proxy.example.com");
    PRISM_REQUIRE(res.port == 1080);
    PRISM_REQUIRE(res.has_auth);
  }
  {
    const auto res =
        prismd::ValidateProxyUrl("http://tokenonly:@proxy.example.com:8080");
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.has_auth);
  }

  // Bracketed IPv6 host.
  {
    const auto res = prismd::ValidateProxyUrl("socks5://[::1]:1080");
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.scheme == "socks5");
    PRISM_REQUIRE(res.host == "::1");
    PRISM_REQUIRE(res.port == 1080);
    PRISM_REQUIRE(!res.has_auth);
  }

  // Exact port boundaries: 1 and 65535.
  {
    const auto min_port = prismd::ValidateProxyUrl("http://proxy.local:1");
    PRISM_REQUIRE(min_port.valid);
    PRISM_REQUIRE(min_port.port == 1);

    const auto max_port =
        prismd::ValidateProxyUrl("https://proxy.local:65535");
    PRISM_REQUIRE(max_port.valid);
    PRISM_REQUIRE(max_port.port == 65535);
  }

  // Exact 253-character hostname boundary accepted.
  {
    const std::string host_253(253, 'a');
    const auto res =
        prismd::ValidateProxyUrl("http://" + host_253 + ":8080");
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.host == host_253);
    PRISM_REQUIRE(res.port == 8080);
    PRISM_REQUIRE(res.error.empty());
  }
}

void TestProxyValidatorControlCharsRejection() {
  const std::vector<std::string> control_char_urls = {
      // Explicit \r, \n, \t in host, port, credentials, scheme, and trailing
      "http://proxy.example.com\r:8080",
      "http://proxy.example.com\n:8080",
      "http://proxy.example.com\t:8080",
      "http://proxy.example.com:8080\r",
      "http://proxy.example.com:8080\n",
      "http://proxy.example.com:8080\t",
      "http://proxy.example.com:8080\r\nX-Injected: 1",
      "\rhttp://proxy.example.com:8080",
      "\nhttp://proxy.example.com:8080",
      "\thttp://proxy.example.com:8080",
      "ht\ttp://proxy.example.com:8080",
      "http://proxy.example.com:80\r80",
      "http://proxy.example.com:80\n80",
      "http://proxy.example.com:80\t80",
      "http://user\r:pass@proxy.example.com:8080",
      "http://user\n:pass@proxy.example.com:8080",
      "http://user\t:pass@proxy.example.com:8080",
      "http://user:pass\r@proxy.example.com:8080",
      "http://user:pass\n@proxy.example.com:8080",
      "http://user:pass\t@proxy.example.com:8080",
      // Spaces and other ASCII control characters (NUL, SOH, US, DEL)
      "http://proxy example.com:8080",
      " http://proxy.example.com:8080",
      "http://proxy.example.com:8080 ",
      std::string("http://proxy.example.com:8080\0", 30),
      std::string("http://proxy\0.example.com:8080", 30),
      std::string("http://proxy\x01.example.com:8080", 30),
      std::string("http://proxy\x1f.example.com:8080", 30),
      std::string("http://proxy\x7f.example.com:8080", 30),
  };

  for (const auto& url : control_char_urls) {
    const auto res = prismd::ValidateProxyUrl(url);
    PRISM_REQUIRE(!res.valid);
    PRISM_REQUIRE(!res.error.empty());
  }
}

void TestProxyValidatorHostLengthAndPortZeroRejection() {
  // >253-char hostnames rejected (254 and 300 chars, plus >253 bracketed IPv6).
  {
    const std::string host_254(254, 'a');
    const auto res_254 =
        prismd::ValidateProxyUrl("http://" + host_254 + ":8080");
    PRISM_REQUIRE(!res_254.valid);
    PRISM_REQUIRE(!res_254.error.empty());

    const std::string host_300(300, 'b');
    const auto res_300 =
        prismd::ValidateProxyUrl("socks5://" + host_300 + ":1080");
    PRISM_REQUIRE(!res_300.valid);
    PRISM_REQUIRE(!res_300.error.empty());

    const std::string ipv6_over(254, '1');
    const auto res_ipv6 =
        prismd::ValidateProxyUrl("https://[" + ipv6_over + "]:443");
    PRISM_REQUIRE(!res_ipv6.valid);
    PRISM_REQUIRE(!res_ipv6.error.empty());
  }

  // Port 0 and other invalid ports rejected.
  const std::vector<std::string> invalid_port_urls = {
      "http://proxy.example.com:0",
      "https://proxy.example.com:0",
      "socks5://127.0.0.1:0",
      "http://user:pass@proxy.example.com:0",
      "socks5://[::1]:0",
      "http://proxy.example.com:0000",
      "http://proxy.example.com:65536",
      "http://proxy.example.com:99999",
      "http://proxy.example.com:4294967296",
      "http://proxy.example.com:-1",
      "http://proxy.example.com:abc",
      "http://proxy.example.com:80a",
      "http://proxy.example.com:",
      "http://proxy.example.com",
      "socks5://[::1]",
  };

  for (const auto& url : invalid_port_urls) {
    const auto res = prismd::ValidateProxyUrl(url);
    PRISM_REQUIRE(!res.valid);
    PRISM_REQUIRE(!res.error.empty());
  }

  // Additional malformed proxy URLs rejected.
  const std::vector<std::string> malformed_urls = {
      "",
      "proxy.example.com:8080",
      "://proxy.example.com:8080",
      "ftp://proxy.example.com:21",
      "socks4://proxy.example.com:1080",
      "http://:8080",
      "http://@proxy.example.com:8080",
      "http://useronly@proxy.example.com:8080",
      "http://:pass@proxy.example.com:8080",
      "http://proxy.example.com:8080/path",
      "http://proxy.example.com:8080?query=1",
      "http://proxy.example.com:8080#frag",
      "socks5://[::1:1080",
      "socks5://::1:1080",
  };

  for (const auto& url : malformed_urls) {
    const auto res = prismd::ValidateProxyUrl(url);
    PRISM_REQUIRE(!res.valid);
    PRISM_REQUIRE(!res.error.empty());
  }
}

}  // namespace

int main() {
  TestProfileBundleValidRoundTrip();
  TestProfileBundleEmptyAndCorruptedRejection();
  TestProfileBundleTraversalRejection();
  TestProxyValidatorValidAcceptance();
  TestProxyValidatorControlCharsRejection();
  TestProxyValidatorHostLengthAndPortZeroRejection();

  std::cout << "{\"suite\":\"prismd_bundle_and_proxy_validator_hardening\","
               "\"status\":\"PASS\"}\n";
  return 0;
}

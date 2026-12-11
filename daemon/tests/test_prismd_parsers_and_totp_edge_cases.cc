// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Adversarial & Boundary Unit Tests for prismd Parsers and TOTP

#include "../src/profiles/cookie_parser.h"
#include "../src/network/proxy_bulk_parser.h"
#include "../src/vault/totp_rfc6238.h"

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

void TestCookieParserEdgeCases() {
  // 1. Empty and whitespace-only inputs yield zero cookies and zero skipped lines.
  {
    const auto empty_res = prismd::ParseNetscapeCookies("");
    PRISM_REQUIRE(empty_res.cookies.empty());
    PRISM_REQUIRE(empty_res.skipped_lines == 0);

    const auto ws_res = prismd::ParseNetscapeCookies("   \r\n\t\t\n  \r\n");
    PRISM_REQUIRE(ws_res.cookies.empty());
    PRISM_REQUIRE(ws_res.skipped_lines == 0);
  }

  // 2. Comments (including indented comments) are ignored and not counted as skipped.
  {
    const std::string comments_only =
        "# Netscape HTTP Cookie File\n"
        "# https://curl.se/docs/http-cookies.html\r\n"
        "   # Indented comment line\n"
        "\t# Tab-indented comment line\n";
    const auto res = prismd::ParseNetscapeCookies(comments_only);
    PRISM_REQUIRE(res.cookies.empty());
    PRISM_REQUIRE(res.skipped_lines == 0);
  }

  // 3. Valid Netscape cookies: standard, #HttpOnly_ prefix, CRLF, mixed-case
  //    booleans, empty value, session expiry (0), and JSON-encoded cookie values.
  {
    const std::string valid_netscape =
        "# Netscape HTTP Cookie File\r\n"
        ".example.com\tTRUE\t/\tFALSE\t1735689600\tsession_id\tabc123\r\n"
        "#HttpOnly_.secure.example.com\ttrue\t/api/v1\tTrue\t0\tauth_tok\t\r\n"
        "prefs.example.org\tfAlSe\t/app\tFaLsE\t-1\tjson_prefs\t{\"theme\":\"dark\",\"flags\":[1,2,3]}\n"
        "no-trailing-newline.test\tTRUE\t/\tTRUE\t9223372036854775807\tmax_exp\tval=with=equals;semi";

    const auto res = prismd::ParseNetscapeCookies(valid_netscape);
    PRISM_REQUIRE(res.skipped_lines == 0);
    PRISM_REQUIRE(res.cookies.size() == 4);

    PRISM_REQUIRE(res.cookies[0].domain == ".example.com");
    PRISM_REQUIRE(res.cookies[0].include_subdomains == true);
    PRISM_REQUIRE(res.cookies[0].path == "/");
    PRISM_REQUIRE(res.cookies[0].secure == false);
    PRISM_REQUIRE(res.cookies[0].expires == 1735689600);
    PRISM_REQUIRE(res.cookies[0].name == "session_id");
    PRISM_REQUIRE(res.cookies[0].value == "abc123");

    PRISM_REQUIRE(res.cookies[1].domain == ".secure.example.com");
    PRISM_REQUIRE(res.cookies[1].include_subdomains == true);
    PRISM_REQUIRE(res.cookies[1].path == "/api/v1");
    PRISM_REQUIRE(res.cookies[1].secure == true);
    PRISM_REQUIRE(res.cookies[1].expires == 0);
    PRISM_REQUIRE(res.cookies[1].name == "auth_tok");
    PRISM_REQUIRE(res.cookies[1].value.empty());

    PRISM_REQUIRE(res.cookies[2].domain == "prefs.example.org");
    PRISM_REQUIRE(res.cookies[2].include_subdomains == false);
    PRISM_REQUIRE(res.cookies[2].path == "/app");
    PRISM_REQUIRE(res.cookies[2].secure == false);
    PRISM_REQUIRE(res.cookies[2].expires == -1);
    PRISM_REQUIRE(res.cookies[2].name == "json_prefs");
    PRISM_REQUIRE(res.cookies[2].value ==
                  R"({"theme":"dark","flags":[1,2,3]})");

    PRISM_REQUIRE(res.cookies[3].domain == "no-trailing-newline.test");
    PRISM_REQUIRE(res.cookies[3].expires == INT64_MAX);
    PRISM_REQUIRE(res.cookies[3].name == "max_exp");
    PRISM_REQUIRE(res.cookies[3].value == "val=with=equals;semi");
  }

  // 4. Malformed lines and raw JSON cookie arrays are safely skipped without crashing.
  {
    const std::string adversarial =
        // Too few fields (6 fields instead of 7)
        ".example.com\tTRUE\t/\tFALSE\t1700000000\tonly_six\n"
        // Too many fields (8 fields)
        ".example.com\tTRUE\t/\tFALSE\t1700000000\tname\tval\textra\n"
        // Empty domain
        "\tTRUE\t/\tFALSE\t1700000000\tname\tval\n"
        // Empty path
        ".example.com\tTRUE\t\tFALSE\t1700000000\tname\tval\n"
        // Empty name
        ".example.com\tTRUE\t/\tFALSE\t1700000000\t\tval\n"
        // Invalid include_subdomains boolean
        ".example.com\tYES\t/\tFALSE\t1700000000\tname\tval\n"
        // Invalid secure boolean
        ".example.com\tTRUE\t/\t1\t1700000000\tname\tval\n"
        // Non-numeric expires
        ".example.com\tTRUE\t/\tFALSE\tnot_a_number\tname\tval\n"
        // Trailing garbage in expires
        ".example.com\tTRUE\t/\tFALSE\t1700000000abc\tname\tval\n"
        // Int64 overflow in expires
        ".example.com\tTRUE\t/\tFALSE\t99999999999999999999999\tname\tval\n"
        // Raw JSON cookie export (unsupported by Netscape format -> skipped cleanly)
        R"([{"domain":".example.com","name":"sid","value":"xyz","secure":true}])"
        "\n"
        // #HttpOnly_ prefix with empty remainder
        "#HttpOnly_\n"
        // One valid cookie at the end to verify parser recovers cleanly
        ".valid.test\tFALSE\t/\tTRUE\t1800000000\tok_cookie\tgood\n";

    const auto res = prismd::ParseNetscapeCookies(adversarial);
    PRISM_REQUIRE(res.cookies.size() == 1);
    PRISM_REQUIRE(res.skipped_lines == 12);
    PRISM_REQUIRE(res.cookies[0].domain == ".valid.test");
    PRISM_REQUIRE(res.cookies[0].name == "ok_cookie");
    PRISM_REQUIRE(res.cookies[0].value == "good");
  }
}

void TestTotpRfc6238EdgeCases() {
  // RFC 6238 Appendix B SHA-1 test secret ("12345678901234567890" in Base32).
  constexpr const char* kRfcSecret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";

  // 1. All 6 official RFC 6238 Appendix B SHA-1 test vectors (8-digit & 6-digit).
  struct RfcVector {
    int64_t timestamp;
    const char* expected_8;
    const char* expected_6;
    uint64_t expected_remaining;
  };
  constexpr RfcVector kVectors[] = {
      {59, "94287082", "287082", 1},
      {1111111109, "07081804", "081804", 1},
      {1111111111, "14050471", "050471", 29},
      {1234567890, "89005924", "005924", 30},
      {2000000000, "69279037", "279037", 10},
      {20000000000LL, "65353130", "353130", 10},
  };

  for (const auto& vec : kVectors) {
    const auto r8 = prismd::GenerateTotpRfc6238(kRfcSecret, vec.timestamp, 30, 8);
    PRISM_REQUIRE(r8.ok);
    PRISM_REQUIRE(r8.code == vec.expected_8);
    PRISM_REQUIRE(r8.remaining_seconds == vec.expected_remaining);
    PRISM_REQUIRE(r8.error.empty());

    const auto r6 = prismd::GenerateTotpRfc6238(kRfcSecret, vec.timestamp, 30, 6);
    PRISM_REQUIRE(r6.ok);
    PRISM_REQUIRE(r6.code == vec.expected_6);
    PRISM_REQUIRE(r6.code.size() == 6);
    PRISM_REQUIRE(r6.remaining_seconds == vec.expected_remaining);
    PRISM_REQUIRE(r6.error.empty());
  }

  // 2. Deterministic 6-digit output & Base32 normalization (lowercase, spaces, dashes, padding).
  {
    const auto normalized = prismd::GenerateTotpRfc6238(
        "  gezd-gnbv\tgy3t qojq\r\ngezd-gnbv-gy3t-qojq====  ", 1234567890, 30, 6);
    PRISM_REQUIRE(normalized.ok);
    PRISM_REQUIRE(normalized.code == "005924");
    PRISM_REQUIRE(normalized.remaining_seconds == 30);

    // Repeated calls at identical timestamp produce identical deterministic output.
    const auto repeat = prismd::GenerateTotpRfc6238(kRfcSecret, 1234567890, 30, 6);
    PRISM_REQUIRE(repeat.ok);
    PRISM_REQUIRE(repeat.code == normalized.code);
    PRISM_REQUIRE(repeat.remaining_seconds == normalized.remaining_seconds);

    // Window boundary check: T=30 and T=59 share the same 30s counter, T=60 advances.
    const auto win_start = prismd::GenerateTotpRfc6238(kRfcSecret, 30, 30, 6);
    const auto win_end = prismd::GenerateTotpRfc6238(kRfcSecret, 59, 30, 6);
    const auto next_win = prismd::GenerateTotpRfc6238(kRfcSecret, 60, 30, 6);
    PRISM_REQUIRE(win_start.ok && win_end.ok && next_win.ok);
    PRISM_REQUIRE(win_start.code == win_end.code);
    PRISM_REQUIRE(win_start.remaining_seconds == 30);
    PRISM_REQUIRE(win_end.remaining_seconds == 1);
    PRISM_REQUIRE(next_win.remaining_seconds == 30);
    PRISM_REQUIRE(next_win.code != win_end.code);
  }

  // 3. Invalid & empty secret handling.
  {
    const char* kBadSecrets[] = {
        "",
        "   \t\r\n---===",
        "A",                 // Too short (< 8 bits decoded -> empty key)
        "GEZDGNBV0",         // '0' invalid in RFC 4648 Base32
        "GEZDGNBV1",         // '1' invalid in RFC 4648 Base32
        "GEZDGNBV8",         // '8' invalid in RFC 4648 Base32
        "GEZDGNBV9",         // '9' invalid in RFC 4648 Base32
        "GEZD!GNBV",         // punctuation invalid
        "GEZD\xFFGNBV",      // non-ASCII byte invalid
    };
    for (const char* bad : kBadSecrets) {
      const auto res = prismd::GenerateTotpRfc6238(bad, 59, 30, 6);
      PRISM_REQUIRE(!res.ok);
      PRISM_REQUIRE(res.code.empty());
      PRISM_REQUIRE(!res.error.empty());
    }
  }

  // 4. Parameter boundary validation (period == 0, digits == 0, digits > 10, digits == 1/10).
  {
    const auto zero_period = prismd::GenerateTotpRfc6238(kRfcSecret, 59, 0, 6);
    PRISM_REQUIRE(!zero_period.ok);
    PRISM_REQUIRE(zero_period.code.empty());
    PRISM_REQUIRE(!zero_period.error.empty());

    const auto zero_digits = prismd::GenerateTotpRfc6238(kRfcSecret, 59, 30, 0);
    PRISM_REQUIRE(!zero_digits.ok);
    PRISM_REQUIRE(zero_digits.code.empty());
    PRISM_REQUIRE(!zero_digits.error.empty());

    const auto too_many_digits =
        prismd::GenerateTotpRfc6238(kRfcSecret, 59, 30, 11);
    PRISM_REQUIRE(!too_many_digits.ok);
    PRISM_REQUIRE(too_many_digits.code.empty());
    PRISM_REQUIRE(!too_many_digits.error.empty());

    const auto one_digit = prismd::GenerateTotpRfc6238(kRfcSecret, 59, 30, 1);
    PRISM_REQUIRE(one_digit.ok);
    PRISM_REQUIRE(one_digit.code == "2");

    const auto ten_digits = prismd::GenerateTotpRfc6238(kRfcSecret, 59, 30, 10);
    PRISM_REQUIRE(ten_digits.ok);
    PRISM_REQUIRE(ten_digits.code.size() == 10);
    for (unsigned char c : ten_digits.code) {
      PRISM_REQUIRE(std::isdigit(c) != 0);
    }
  }

  // 5. Fallback to current wall clock when unix_time <= 0.
  {
    const auto live_zero = prismd::GenerateTotpRfc6238(kRfcSecret, 0, 30, 6);
    PRISM_REQUIRE(live_zero.ok);
    PRISM_REQUIRE(live_zero.code.size() == 6);
    for (unsigned char c : live_zero.code) {
      PRISM_REQUIRE(std::isdigit(c) != 0);
    }
    PRISM_REQUIRE(live_zero.remaining_seconds >= 1 &&
                  live_zero.remaining_seconds <= 30);

    const auto live_neg = prismd::GenerateTotpRfc6238(kRfcSecret, -42, 30, 6);
    PRISM_REQUIRE(live_neg.ok);
    PRISM_REQUIRE(live_neg.code.size() == 6);
  }
}

void TestProxyBulkParserEdgeCases() {
  // 1. Empty, whitespace-only, and comment-only inputs.
  {
    const auto empty_res = prismd::ParseBulkProxyList("");
    PRISM_REQUIRE(empty_res.entries.empty());
    PRISM_REQUIRE(empty_res.skipped_lines == 0);

    const auto ws_comments = prismd::ParseBulkProxyList(
        "\n   \r\n\t\t\n# comment 1\n   # indented comment\r\n");
    PRISM_REQUIRE(ws_comments.entries.empty());
    PRISM_REQUIRE(ws_comments.skipped_lines == 0);
  }

  // 2. Valid HTTP and SOCKS5 lines with and without auth, schemeless lines,
  //    case-insensitive schemes, boundary ports (1 and 65535), trailing slash, IPv6.
  {
    const std::string valid_proxies =
        "# Proxy pool\r\n"
        "http://alice:s3cr3t@proxy1.example.com:8080\r\n"
        "SOCKS5://bob:p@ss:word@198.51.100.10:1080/\n"
        "HTTP://203.0.113.5:1\n"
        "socks5://[::1]:65535\n"
        "192.0.2.44:3128:charlie:hunter2\n"
        "[2001:db8::1]:8443\n"
        "  proxy-no-auth.internal:8888  \n";

    const auto res = prismd::ParseBulkProxyList(valid_proxies);
    PRISM_REQUIRE(res.skipped_lines == 0);
    PRISM_REQUIRE(res.entries.size() == 7);

    PRISM_REQUIRE(res.entries[0].scheme == "http");
    PRISM_REQUIRE(res.entries[0].host == "proxy1.example.com");
    PRISM_REQUIRE(res.entries[0].port == 8080);
    PRISM_REQUIRE(res.entries[0].username == "alice");
    PRISM_REQUIRE(res.entries[0].password == "s3cr3t");

    // Password containing '@' and ':' is preserved via rfind('@') and first ':'.
    PRISM_REQUIRE(res.entries[1].scheme == "socks5");
    PRISM_REQUIRE(res.entries[1].host == "198.51.100.10");
    PRISM_REQUIRE(res.entries[1].port == 1080);
    PRISM_REQUIRE(res.entries[1].username == "bob");
    PRISM_REQUIRE(res.entries[1].password == "p@ss:word");

    PRISM_REQUIRE(res.entries[2].scheme == "http");
    PRISM_REQUIRE(res.entries[2].host == "203.0.113.5");
    PRISM_REQUIRE(res.entries[2].port == 1);
    PRISM_REQUIRE(res.entries[2].username.empty());
    PRISM_REQUIRE(res.entries[2].password.empty());

    PRISM_REQUIRE(res.entries[3].scheme == "socks5");
    PRISM_REQUIRE(res.entries[3].host == "::1");
    PRISM_REQUIRE(res.entries[3].port == 65535);

    PRISM_REQUIRE(res.entries[4].scheme == "http");
    PRISM_REQUIRE(res.entries[4].host == "192.0.2.44");
    PRISM_REQUIRE(res.entries[4].port == 3128);
    PRISM_REQUIRE(res.entries[4].username == "charlie");
    PRISM_REQUIRE(res.entries[4].password == "hunter2");

    PRISM_REQUIRE(res.entries[5].scheme == "http");
    PRISM_REQUIRE(res.entries[5].host == "2001:db8::1");
    PRISM_REQUIRE(res.entries[5].port == 8443);

    PRISM_REQUIRE(res.entries[6].scheme == "http");
    PRISM_REQUIRE(res.entries[6].host == "proxy-no-auth.internal");
    PRISM_REQUIRE(res.entries[6].port == 8888);
  }

  // 3. Adversarial & invalid lines: bad schemes, out-of-range ports, malformed auth/hosts.
  {
    const std::string invalid_proxies =
        // Invalid schemes
        "https://proxy.example.com:443\n"
        "socks4://proxy.example.com:1080\n"
        "socks5h://proxy.example.com:1080\n"
        "ftp://proxy.example.com:21\n"
        "://proxy.example.com:8080\n"
        // Port out-of-range and non-numeric ports
        "http://proxy.example.com:0\n"
        "http://proxy.example.com:65536\n"
        "http://proxy.example.com:99999999999\n"
        "http://proxy.example.com:-80\n"
        "http://proxy.example.com:80a\n"
        "http://proxy.example.com:\n"
        // Malformed auth & paths
        "http://useronly@proxy.example.com:8080\n"
        "http://:nopassuser@proxy.example.com:8080\n"
        "http://proxy.example.com:8080/path\n"
        // Malformed hosts & brackets
        "http://:8080\n"
        "http://bad host:8080\n"
        "http://[::1:8080\n"
        "http://[]:8080\n"
        // Malformed schemeless lines
        "just-a-hostname\n"
        "192.0.2.1:8080:user_without_pass\n"
        "192.0.2.1:8080::empty_user\n"
        "192.0.2.1:0\n"
        "192.0.2.1:70000\n"
        // Valid trailing entry to confirm clean recovery
        "socks5://okuser:okpass@198.51.100.99:9050\n";

    const auto res = prismd::ParseBulkProxyList(invalid_proxies);
    PRISM_REQUIRE(res.entries.size() == 1);
    PRISM_REQUIRE(res.skipped_lines == 23);
    PRISM_REQUIRE(res.entries[0].scheme == "socks5");
    PRISM_REQUIRE(res.entries[0].host == "198.51.100.99");
    PRISM_REQUIRE(res.entries[0].port == 9050);
    PRISM_REQUIRE(res.entries[0].username == "okuser");
    PRISM_REQUIRE(res.entries[0].password == "okpass");
  }
}

}  // namespace

int main() {
  TestCookieParserEdgeCases();
  TestTotpRfc6238EdgeCases();
  TestProxyBulkParserEdgeCases();
  std::cout
      << R"({"suite":"prismd_parsers_and_totp_edge_cases","status":"PASS"})"
      << '\n';
  return 0;
}

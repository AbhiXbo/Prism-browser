// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Unit Tests for BackupVerifier and CookieParser Hardening

#include "backup_verifier.h"
#include "cookie_parser.h"
#include "crypto_vault.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

std::string ToUpperAscii(std::string s) {
  for (char& ch : s) {
    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  }
  return s;
}

std::string ToMixedCaseHex(std::string s) {
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (i % 2 == 0) {
      s[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[i])));
    } else {
      s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
    }
  }
  return s;
}

void TestBackupVerifierValidVerification() {
  const std::string bundle_json =
      R"({"schema":"prism.profile.bundle.v1","id":"prof-backup-01","name":"Ops","engine_flavor":"chromium","tags":["prod","eu-west"]})";
  const std::string expected_lower = prismd::Sha256Hex(bundle_json);
  PRISM_REQUIRE(expected_lower.size() == 64);

  // Lowercase hex digest matches deterministically.
  {
    const prismd::BackupVerifyResult res =
        prismd::VerifyProfileBundleDigest(bundle_json, expected_lower);
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.computed_sha256 == expected_lower);
    PRISM_REQUIRE(res.expected_sha256 == expected_lower);
    PRISM_REQUIRE(res.byte_length == bundle_json.size());
  }

  // Uppercase hex digest matches case-insensitively.
  {
    const std::string expected_upper = ToUpperAscii(expected_lower);
    const prismd::BackupVerifyResult res =
        prismd::VerifyProfileBundleDigest(bundle_json, expected_upper);
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.computed_sha256 == expected_lower);
    PRISM_REQUIRE(res.expected_sha256 == expected_upper);
    PRISM_REQUIRE(res.byte_length == bundle_json.size());
  }

  // Mixed-case hex digest matches case-insensitively.
  {
    const std::string expected_mixed = ToMixedCaseHex(expected_lower);
    const prismd::BackupVerifyResult res =
        prismd::VerifyProfileBundleDigest(bundle_json, expected_mixed);
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.computed_sha256 == expected_lower);
    PRISM_REQUIRE(res.expected_sha256 == expected_mixed);
    PRISM_REQUIRE(res.byte_length == bundle_json.size());
  }

  // Minimal 2-byte valid payload ("{}") verifies cleanly.
  {
    const std::string minimal = "{}";
    const std::string digest = prismd::Sha256Hex(minimal);
    const prismd::BackupVerifyResult res =
        prismd::VerifyProfileBundleDigest(minimal, digest);
    PRISM_REQUIRE(res.valid);
    PRISM_REQUIRE(res.computed_sha256 == digest);
    PRISM_REQUIRE(res.byte_length == 2);
  }
}

void TestBackupVerifierEmptyOversizedAndNulRejection() {
  const std::string valid_bundle = R"({"id":"prof-01"})";
  const std::string valid_digest = prismd::Sha256Hex(valid_bundle);
  PRISM_REQUIRE(valid_digest.size() == 64);

  // Empty bundle rejected even if paired with SHA-256 of empty string.
  {
    const std::string empty_sha256 = prismd::Sha256Hex("");
    const prismd::BackupVerifyResult res =
        prismd::VerifyProfileBundleDigest("", empty_sha256);
    PRISM_REQUIRE(!res.valid);
    PRISM_REQUIRE(res.byte_length == 0);
    PRISM_REQUIRE(res.computed_sha256.empty());
    PRISM_REQUIRE(res.expected_sha256.empty());
  }

  // Empty bundle + empty expected digest rejected.
  {
    const prismd::BackupVerifyResult res =
        prismd::VerifyProfileBundleDigest("", "");
    PRISM_REQUIRE(!res.valid);
    PRISM_REQUIRE(res.byte_length == 0);
    PRISM_REQUIRE(res.computed_sha256.empty());
    PRISM_REQUIRE(res.expected_sha256.empty());
  }

  // NUL-byte injection inside bundle_json rejected (leading, embedded, trailing, NUL-only).
  const std::vector<std::string> nul_bundles = {
      std::string("\0", 1),
      std::string("\0{\"id\":\"prof-01\"}", 17),
      std::string("{\"id\":\"prof\0-01\"}", 17),
      std::string("{\"id\":\"prof-01\"}\0", 17),
  };
  for (const auto& bad_bundle : nul_bundles) {
    const std::string matching_digest = prismd::Sha256Hex(bad_bundle);
    const prismd::BackupVerifyResult res =
        prismd::VerifyProfileBundleDigest(bad_bundle, matching_digest);
    PRISM_REQUIRE(!res.valid);
    PRISM_REQUIRE(res.byte_length == bad_bundle.size());
    PRISM_REQUIRE(res.computed_sha256.empty());
    PRISM_REQUIRE(res.expected_sha256.empty());
  }

  // NUL-byte injection inside expected_sha256 rejected.
  {
    std::string nul_middle = valid_digest;
    nul_middle[32] = '\0';
    const std::vector<std::string> nul_digests = {
        std::string("\0", 1),
        nul_middle,
        valid_digest + std::string("\0", 1),
        std::string("\0", 1) + valid_digest.substr(1),
    };
    for (const auto& bad_digest : nul_digests) {
      const prismd::BackupVerifyResult res =
          prismd::VerifyProfileBundleDigest(valid_bundle, bad_digest);
      PRISM_REQUIRE(!res.valid);
      PRISM_REQUIRE(res.byte_length == valid_bundle.size());
      PRISM_REQUIRE(res.computed_sha256.empty());
      PRISM_REQUIRE(res.expected_sha256.empty());
    }
  }

  // Oversized backup payload (> 64 MiB) rejected without hashing.
  {
    const std::string oversized(prismd::kMaxBackupBundleBytes + 1, 'x');
    const prismd::BackupVerifyResult res =
        prismd::VerifyProfileBundleDigest(oversized, valid_digest);
    PRISM_REQUIRE(!res.valid);
    PRISM_REQUIRE(res.byte_length == prismd::kMaxBackupBundleBytes + 1);
    PRISM_REQUIRE(res.computed_sha256.empty());
    PRISM_REQUIRE(res.expected_sha256.empty());
  }
}

void TestBackupVerifierMalformedAndMismatchRejection() {
  const std::string bundle = R"({"id":"prof-verify","version":1})";
  const std::string digest = prismd::Sha256Hex(bundle);
  PRISM_REQUIRE(digest.size() == 64);

  // Empty, short, and long digests rejected.
  {
    const auto empty_exp = prismd::VerifyProfileBundleDigest(bundle, "");
    PRISM_REQUIRE(!empty_exp.valid);
    PRISM_REQUIRE(empty_exp.computed_sha256 == digest);
    PRISM_REQUIRE(empty_exp.expected_sha256.empty());

    const std::string short_63 = digest.substr(0, 63);
    const auto short_res = prismd::VerifyProfileBundleDigest(bundle, short_63);
    PRISM_REQUIRE(!short_res.valid);
    PRISM_REQUIRE(short_res.computed_sha256 == digest);
    PRISM_REQUIRE(short_res.expected_sha256 == short_63);

    const std::string long_65 = digest + "0";
    const auto long_res = prismd::VerifyProfileBundleDigest(bundle, long_65);
    PRISM_REQUIRE(!long_res.valid);
    PRISM_REQUIRE(long_res.computed_sha256 == digest);
    PRISM_REQUIRE(long_res.expected_sha256.empty());

    const auto ws_padded =
        prismd::VerifyProfileBundleDigest(bundle, " " + digest);
    PRISM_REQUIRE(!ws_padded.valid);
    PRISM_REQUIRE(ws_padded.expected_sha256.empty());

    const auto nl_padded =
        prismd::VerifyProfileBundleDigest(bundle, digest + "\n");
    PRISM_REQUIRE(!nl_padded.valid);
    PRISM_REQUIRE(nl_padded.expected_sha256.empty());
  }

  // Non-hex characters inside 64-byte expected_sha256 rejected.
  const std::vector<char> non_hex_chars = {'g', 'G', 'z', ' ', '-', '\n',
                                           '\r', '\t', '/', '\x7f'};
  for (char bad_ch : non_hex_chars) {
    std::string bad_digest = digest;
    bad_digest[10] = bad_ch;
    const auto res = prismd::VerifyProfileBundleDigest(bundle, bad_digest);
    PRISM_REQUIRE(!res.valid);
    PRISM_REQUIRE(res.computed_sha256 == digest);
    PRISM_REQUIRE(res.expected_sha256 == bad_digest);
  }

  // Single-character digest mismatches (first, middle, last byte) rejected.
  for (std::size_t idx : {std::size_t{0}, std::size_t{31}, std::size_t{63}}) {
    std::string mutated = digest;
    mutated[idx] = (mutated[idx] == '0') ? '1' : '0';
    const auto res = prismd::VerifyProfileBundleDigest(bundle, mutated);
    PRISM_REQUIRE(!res.valid);
    PRISM_REQUIRE(res.computed_sha256 == digest);
    PRISM_REQUIRE(res.expected_sha256 == mutated);
  }

  // Tampered bundle payload against original digest rejected.
  {
    const std::string tampered = bundle + " ";
    const auto res = prismd::VerifyProfileBundleDigest(tampered, digest);
    PRISM_REQUIRE(!res.valid);
    PRISM_REQUIRE(res.byte_length == tampered.size());
    PRISM_REQUIRE(res.computed_sha256 != digest);
    PRISM_REQUIRE(res.expected_sha256 == digest);
  }
}

void TestCookieParserValidNetscapeAndJsonValues() {
  // Empty, whitespace-only, and comment-only files yield 0 cookies and 0 skipped.
  {
    const auto empty_res = prismd::ParseNetscapeCookies("");
    PRISM_REQUIRE(empty_res.cookies.empty());
    PRISM_REQUIRE(empty_res.skipped_lines == 0);

    const auto ws_comments = prismd::ParseNetscapeCookies(
        "# Netscape HTTP Cookie File\r\n"
        "   # Indented comment\n"
        "\t# Tab-indented comment\n"
        "   \t  \r\n");
    PRISM_REQUIRE(ws_comments.cookies.empty());
    PRISM_REQUIRE(ws_comments.skipped_lines == 0);
  }

  // Valid Netscape lines including #HttpOnly_, CRLF, mixed-case booleans,
  // empty values, extreme int64 expiries, and JSON-formatted cookie values.
  {
    const std::string payload =
        "# Netscape HTTP Cookie File\r\n"
        ".example.com\tTRUE\t/\tFALSE\t1735689600\tsid\ttok_abc123\r\n"
        "#HttpOnly_.auth.example.com\ttrue\t/v2\tTrUe\t0\tjwt\t\r\n"
        "app.example.org\tFaLsE\t/prefs\tfalse\t-1\tstate_json\t"
        R"({"theme":"dark","roles":["admin","ops"],"meta":{"v":2}})"
        "\n"
        "edge.example.net\tTRUE\t/\tTRUE\t9223372036854775807\tmax_exp\t"
        R"([{"k":"v"},{"n":42}])"
        "\n"
        "min.example.net\tFALSE\t/\tFALSE\t-9223372036854775808\tmin_exp\tok";

    const auto res = prismd::ParseNetscapeCookies(payload);
    PRISM_REQUIRE(res.skipped_lines == 0);
    PRISM_REQUIRE(res.cookies.size() == 5);

    PRISM_REQUIRE(res.cookies[0].domain == ".example.com");
    PRISM_REQUIRE(res.cookies[0].include_subdomains);
    PRISM_REQUIRE(res.cookies[0].path == "/");
    PRISM_REQUIRE(!res.cookies[0].secure);
    PRISM_REQUIRE(res.cookies[0].expires == 1735689600);
    PRISM_REQUIRE(res.cookies[0].name == "sid");
    PRISM_REQUIRE(res.cookies[0].value == "tok_abc123");

    PRISM_REQUIRE(res.cookies[1].domain == ".auth.example.com");
    PRISM_REQUIRE(res.cookies[1].include_subdomains);
    PRISM_REQUIRE(res.cookies[1].path == "/v2");
    PRISM_REQUIRE(res.cookies[1].secure);
    PRISM_REQUIRE(res.cookies[1].expires == 0);
    PRISM_REQUIRE(res.cookies[1].name == "jwt");
    PRISM_REQUIRE(res.cookies[1].value.empty());

    PRISM_REQUIRE(res.cookies[2].domain == "app.example.org");
    PRISM_REQUIRE(!res.cookies[2].include_subdomains);
    PRISM_REQUIRE(res.cookies[2].path == "/prefs");
    PRISM_REQUIRE(!res.cookies[2].secure);
    PRISM_REQUIRE(res.cookies[2].expires == -1);
    PRISM_REQUIRE(res.cookies[2].name == "state_json");
    PRISM_REQUIRE(
        res.cookies[2].value ==
        R"({"theme":"dark","roles":["admin","ops"],"meta":{"v":2}})");

    PRISM_REQUIRE(res.cookies[3].domain == "edge.example.net");
    PRISM_REQUIRE(res.cookies[3].expires == std::numeric_limits<int64_t>::max());
    PRISM_REQUIRE(res.cookies[3].name == "max_exp");
    PRISM_REQUIRE(res.cookies[3].value == R"([{"k":"v"},{"n":42}])");

    PRISM_REQUIRE(res.cookies[4].domain == "min.example.net");
    PRISM_REQUIRE(res.cookies[4].expires == std::numeric_limits<int64_t>::min());
    PRISM_REQUIRE(res.cookies[4].name == "min_exp");
    PRISM_REQUIRE(res.cookies[4].value == "ok");
  }
}

void TestCookieParserNulInjectionAndOversizedRejection() {
  const std::string valid_line =
      ".example.com\tTRUE\t/\tTRUE\t1800000000\tsid\tgoodval\n";

  // NUL byte anywhere in payload rejects the entire input cleanly (0 cookies, 1 skipped).
  const std::vector<std::string> nul_payloads = {
      std::string("\0", 1),
      std::string("\0", 1) + valid_line,
      valid_line + std::string("\0", 1),
      // NUL inside domain
      std::string(".ex\0ample.com\tTRUE\t/\tTRUE\t1800000000\tsid\tval\n", 45),
      // NUL inside path
      std::string(".example.com\tTRUE\t/\0api\tTRUE\t1800000000\tsid\tval\n",
                  47),
      // NUL inside name
      std::string(".example.com\tTRUE\t/\tTRUE\t1800000000\ts\0id\tval\n", 45),
      // NUL inside value
      std::string(".example.com\tTRUE\t/\tTRUE\t1800000000\tsid\tv\0al\n", 45),
      // NUL inside comment before valid line
      std::string("# comment\0hidden\n", 17) + valid_line,
      // Valid first line followed by NUL-injected second line (no partial leak)
      valid_line +
          std::string(".other.com\tFALSE\t/\tFALSE\t0\tk\tbad\0val\n", 38),
  };

  for (const auto& payload : nul_payloads) {
    const auto res = prismd::ParseNetscapeCookies(payload);
    PRISM_REQUIRE(res.cookies.empty());
    PRISM_REQUIRE(res.skipped_lines == 1);
  }

  // Oversized payload (> 16 MiB) rejected cleanly before parsing.
  {
    const std::string oversized(prismd::kMaxCookieInputBytes + 1, '#');
    const auto res = prismd::ParseNetscapeCookies(oversized);
    PRISM_REQUIRE(res.cookies.empty());
    PRISM_REQUIRE(res.skipped_lines == 1);
  }
}

void TestCookieParserMalformedLineResilience() {
  const std::string mixed =
      // Valid cookie #1 at start
      ".first.example\tTRUE\t/\tFALSE\t1700000001\tc1\tv1\n"
      // 1. Single token (no tabs)
      "malformed-no-tabs\n"
      // 2. Too few fields (6 fields)
      ".example.com\tTRUE\t/\tFALSE\t1700000000\tmissing_value\n"
      // 3. Too many fields (8 fields)
      ".example.com\tTRUE\t/\tFALSE\t1700000000\tname\tval\textra\n"
      // 4. Empty domain
      "\tTRUE\t/\tFALSE\t1700000000\tname\tval\n"
      // 5. Empty path
      ".example.com\tTRUE\t\tFALSE\t1700000000\tname\tval\n"
      // 6. Empty name
      ".example.com\tTRUE\t/\tFALSE\t1700000000\t\tval\n"
      // 7. Invalid include_subdomains token
      ".example.com\tYES\t/\tFALSE\t1700000000\tname\tval\n"
      // 8. Invalid include_subdomains length
      ".example.com\tTRUEE\t/\tFALSE\t1700000000\tname\tval\n"
      // 9. Invalid secure token
      ".example.com\tTRUE\t/\t1\t1700000000\tname\tval\n"
      // 10. Whitespace-padded boolean
      ".example.com\t TRUE \t/\tFALSE\t1700000000\tname\tval\n"
      // 11. Empty expires
      ".example.com\tTRUE\t/\tFALSE\t\tname\tval\n"
      // 12. Non-numeric expires
      ".example.com\tTRUE\t/\tFALSE\tabc\tname\tval\n"
      // 13. Leading '+' in expires (rejected by std::from_chars)
      ".example.com\tTRUE\t/\tFALSE\t+1700000000\tname\tval\n"
      // 14. Trailing garbage in expires
      ".example.com\tTRUE\t/\tFALSE\t1700000000xyz\tname\tval\n"
      // 15. Positive int64 overflow in expires
      ".example.com\tTRUE\t/\tFALSE\t99999999999999999999999\tname\tval\n"
      // 16. Negative int64 underflow in expires
      ".example.com\tTRUE\t/\tFALSE\t-99999999999999999999999\tname\tval\n"
      // 17. Bare #HttpOnly_ prefix
      "#HttpOnly_\n"
      // 18. #HttpOnly_ with empty domain
      "#HttpOnly_\tTRUE\t/\tFALSE\t1700000000\tname\tval\n"
      // 19. Single-line raw JSON cookie array (skipped cleanly)
      R"([{"domain":".example.com","name":"sid","value":"xyz","secure":true}])"
      "\n"
      // 20-23. Multi-line raw JSON cookie object (4 lines skipped cleanly)
      "{\n"
      "  \"domain\": \".example.com\",\n"
      "  \"name\": \"sid\"\n"
      "}\n"
      // Comment and blank line should NOT increment skipped_lines
      "# benign comment between bad and good lines\n"
      "   \r\n"
      // Valid cookie #2 at end confirms full recovery
      "#HttpOnly_.last.example\tFALSE\t/app\tTRUE\t1800000002\tc2\t{\"ok\":true}\n";

  const auto res = prismd::ParseNetscapeCookies(mixed);
  PRISM_REQUIRE(res.cookies.size() == 2);
  PRISM_REQUIRE(res.skipped_lines == 23);

  PRISM_REQUIRE(res.cookies[0].domain == ".first.example");
  PRISM_REQUIRE(res.cookies[0].include_subdomains);
  PRISM_REQUIRE(res.cookies[0].path == "/");
  PRISM_REQUIRE(!res.cookies[0].secure);
  PRISM_REQUIRE(res.cookies[0].expires == 1700000001);
  PRISM_REQUIRE(res.cookies[0].name == "c1");
  PRISM_REQUIRE(res.cookies[0].value == "v1");

  PRISM_REQUIRE(res.cookies[1].domain == ".last.example");
  PRISM_REQUIRE(!res.cookies[1].include_subdomains);
  PRISM_REQUIRE(res.cookies[1].path == "/app");
  PRISM_REQUIRE(res.cookies[1].secure);
  PRISM_REQUIRE(res.cookies[1].expires == 1800000002);
  PRISM_REQUIRE(res.cookies[1].name == "c2");
  PRISM_REQUIRE(res.cookies[1].value == R"({"ok":true})");
}

}  // namespace

int main() {
  TestBackupVerifierValidVerification();
  TestBackupVerifierEmptyOversizedAndNulRejection();
  TestBackupVerifierMalformedAndMismatchRejection();
  TestCookieParserValidNetscapeAndJsonValues();
  TestCookieParserNulInjectionAndOversizedRejection();
  TestCookieParserMalformedLineResilience();

  std::cout << "{\"suite\":\"prismd_backup_and_cookie_hardening\","
               "\"status\":\"PASS\"}\n";
  return 0;
}

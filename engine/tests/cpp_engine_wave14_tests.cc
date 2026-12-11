// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v17.0.0 (Wave 14) — C++20 Unit Tests (#31 Cursor Biometrics & #32 Autofill Isolation)

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <string>

#include "prism/autofill_vault/prism_autofill_isolation.h"
#include "prism/cursor_biometrics/prism_cursor_biometrics.h"

namespace {

void TestCursorBiometrics() {
  using namespace prism::cursor_biometrics;

  // Deterministic PCG64 stream repeatability and stream separation.
  SessionRng rng1(0xC0FFEE17ULL, 1);
  SessionRng rng2(0xC0FFEE17ULL, 1);
  SessionRng rng_other_stream(0xC0FFEE17ULL, 2);
  bool any_diff = false;
  for (int i = 0; i < 10; ++i) {
    const std::uint64_t v1 = rng1.NextU64();
    const std::uint64_t v2 = rng2.NextU64();
    const std::uint64_t v3 = rng_other_stream.NextU64();
    assert(v1 == v2);
    if (v1 != v3) {
      any_diff = true;
    }
  }
  assert(any_diff);

  // RNG boundary checks: degenerate uniform, zero-stddev Gaussian, Bernoulli extremes.
  assert(std::abs(rng1.Uniform(5.0, 5.0) - 5.0) < 1e-12);
  assert(std::abs(rng1.Uniform(5.0, 2.0) - 5.0) < 1e-12);
  assert(std::abs(rng1.NextGaussian(3.5, 0.0) - 3.5) < 1e-12);
  assert(!rng1.Bernoulli(0.0));
  assert(!rng1.Bernoulli(-0.5));
  assert(rng1.Bernoulli(1.0));
  assert(rng1.Bernoulli(1.5));

  CursorTrajectoryGenerator traj;
  const double d_short = traj.EstimateFittsDurationMs(50.0, 24.0);
  const double d_long = traj.EstimateFittsDurationMs(800.0, 24.0);
  assert(d_long > d_short);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(-0.5) - 0.0) < 1e-9);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(0.0) - 0.0) < 1e-9);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(0.5) - 0.5) < 1e-9);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(1.0) - 1.0) < 1e-9);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(1.5) - 1.0) < 1e-9);

  // Zero-distance trajectory boundary check.
  SessionRng r_zero(12345ULL);
  const auto zero_pts = traj.Generate({100.0, 200.0}, {100.0, 200.0}, r_zero, 75.0, 24.0);
  assert(zero_pts.size() == 1U);
  assert(std::abs(zero_pts[0].x - 100.0) < 1e-9);
  assert(std::abs(zero_pts[0].y - 200.0) < 1e-9);
  assert(std::abs(zero_pts[0].timestamp_ms - 75.0) < 1e-9);
  assert(std::abs(zero_pts[0].velocity_px_per_s - 0.0) < 1e-9);

  SessionRng r_path(424242ULL);
  const auto pts = traj.Generate({10.0, 20.0}, {610.0, 420.0}, r_path, 100.0, 32.0);
  assert(pts.size() >= 10U);
  assert(std::abs(pts.front().x - 10.0) < 1e-9);
  assert(std::abs(pts.front().y - 20.0) < 1e-9);
  assert(std::abs(pts.back().x - 610.0) < 1e-9);
  assert(std::abs(pts.back().y - 420.0) < 1e-9);
  for (std::size_t i = 1; i < pts.size(); ++i) {
    assert(pts[i].timestamp_ms > pts[i - 1].timestamp_ms);
  }

  // Trajectory determinism with identical seed.
  SessionRng r_path_dup(424242ULL);
  const auto pts_dup = traj.Generate({10.0, 20.0}, {610.0, 420.0}, r_path_dup, 100.0, 32.0);
  assert(pts_dup.size() == pts.size());
  for (std::size_t i = 0; i < pts.size(); ++i) {
    assert(std::abs(pts[i].x - pts_dup[i].x) < 1e-12);
    assert(std::abs(pts[i].y - pts_dup[i].y) < 1e-12);
    assert(std::abs(pts[i].timestamp_ms - pts_dup[i].timestamp_ms) < 1e-12);
  }

  KeystrokeCadenceGenerator keys;
  assert(std::abs(keys.DigraphMultiplier('\0', 'a') - 1.0) < 1e-9);
  assert(keys.DigraphMultiplier('t', 'h') < keys.DigraphMultiplier('d', 'e') + 0.5);

  // Empty input boundary check.
  SessionRng r_empty_keys(777ULL);
  assert(keys.GenerateSequence("", r_empty_keys, 0.0).empty());

  SessionRng r_keys(99917ULL);
  const auto evs = keys.GenerateSequence("Hello Prism!", r_keys, 500.0);
  assert(evs.size() == 12U);
  for (std::size_t i = 0; i < evs.size(); ++i) {
    assert(evs[i].key_up_ms > evs[i].key_down_ms);
    if (i > 0) {
      assert(evs[i].key_down_ms > evs[i - 1].key_down_ms);
    }
  }

  // Keystroke sequence determinism with identical seed.
  SessionRng r_keys_dup(99917ULL);
  const auto evs_dup = keys.GenerateSequence("Hello Prism!", r_keys_dup, 500.0);
  assert(evs_dup.size() == evs.size());
  for (std::size_t i = 0; i < evs.size(); ++i) {
    assert(evs[i].key == evs_dup[i].key);
    assert(std::abs(evs[i].key_down_ms - evs_dup[i].key_down_ms) < 1e-12);
    assert(std::abs(evs[i].key_up_ms - evs_dup[i].key_up_ms) < 1e-12);
  }

  // Pointer lock delta coarsening: null pointers, non-finite inputs, quantization, clamping, -0.0.
  double qx = 99.0;
  double qy = 99.0;
  assert(!CoarsenPointerLockDelta(1.0, 2.0, nullptr, &qy));
  assert(!CoarsenPointerLockDelta(1.0, 2.0, &qx, nullptr));
  assert(!CoarsenPointerLockDelta(std::numeric_limits<double>::quiet_NaN(), 1.0, &qx, &qy));
  assert(!CoarsenPointerLockDelta(1.0, std::numeric_limits<double>::infinity(), &qx, &qy));
  assert(!CoarsenPointerLockDelta(-std::numeric_limits<double>::infinity(), 1.0, &qx, &qy));
  assert(std::abs(qx - 99.0) < 1e-12 && std::abs(qy - 99.0) < 1e-12);

  assert(CoarsenPointerLockDelta(1.24, -1.26, &qx, &qy));
  assert(std::abs(qx - 1.0) < 1e-12);
  assert(std::abs(qy - (-1.5)) < 1e-12);

  assert(CoarsenPointerLockDelta(99999.0, -99999.0, &qx, &qy));
  assert(std::abs(qx - kPointerLockMaxAbsDeltaPx) < 1e-12);
  assert(std::abs(qy - (-kPointerLockMaxAbsDeltaPx)) < 1e-12);

  assert(CoarsenPointerLockDelta(-0.01, -0.0, &qx, &qy));
  assert(qx == 0.0 && !std::signbit(qx));
  assert(qy == 0.0 && !std::signbit(qy));
}

void TestAutofillIsolation() {
  using namespace prism::autofill_vault;

  // Constant-time comparison and null/zero-length SecureZeroMemory boundary checks.
  assert(ConstantTimeEquals("", ""));
  assert(!ConstantTimeEquals("abc", "abcd"));
  assert(!ConstantTimeEquals("abc", "abd"));
  SecureZeroMemory(nullptr, 16U);

  // OriginScope validation & trustworthiness boundaries.
  OriginScope invalid_port{"profile-alpha", "https", "app.example.com", 0};
  assert(!invalid_port.IsValid());
  assert(invalid_port.ToCanonicalOrigin() == "<invalid-origin>");
  OriginScope invalid_host{"profile-alpha", "https", "bad/host", 443};
  assert(!invalid_host.IsValid());
  OriginScope loopback_http{"profile-alpha", "http", "localhost", 8080};
  assert(loopback_http.IsValid());
  assert(IsTrustworthyOrigin(loopback_http));
  OriginScope remote_http{"profile-alpha", "http", "insecure.example.com", 80};
  assert(remote_http.IsValid());
  assert(!IsTrustworthyOrigin(remote_http));

  AutofillIsolationVault vault;

  // Invalid record_id or invalid scope must be rejected by StoreCredential.
  CredentialEntry bad_entry;
  bad_entry.record_id = "";
  bad_entry.scope = {"profile-alpha", "https", "app.example.com", 443};
  assert(!vault.StoreCredential(std::move(bad_entry), 900));

  CredentialEntry entry;
  entry.record_id = "cred-alpha-1";
  entry.scope = {"profile-alpha", "HTTPS", "App.Example.COM", 443};
  entry.username = SecureString("alice_user");
  entry.email = SecureString("alice@example.com");
  entry.password = SecureString("S3cr3t!Pass#17");
  entry.otp = SecureString("482910");
  assert(vault.StoreCredential(std::move(entry), 1000));
  assert(vault.CountForProfile("profile-alpha") == 1U);

  // Overwriting an existing record_id under a different scope must fail.
  CredentialEntry hijacked_entry;
  hijacked_entry.record_id = "cred-alpha-1";
  hijacked_entry.scope = {"profile-beta", "https", "app.example.com", 443};
  hijacked_entry.password = SecureString("EvilPass");
  assert(!vault.StoreCredential(std::move(hijacked_entry), 1001));

  // Cross-profile fill MUST be denied.
  FillRequest cross_prof;
  cross_prof.request_id = 1;
  cross_prof.target_scope = {"profile-beta", "https", "app.example.com", 443};
  cross_prof.field = {"password", "current-password", "password"};
  cross_prof.has_explicit_user_gesture = true;
  cross_prof.user_gesture_token = 77;
  auto r_cross = vault.RequestAutofill(cross_prof);
  assert(!r_cross.Allowed());
  assert(r_cross.status == FillStatus::kDeniedCrossProfile);

  // Cross-origin fill MUST be denied.
  FillRequest cross_orig = cross_prof;
  cross_orig.request_id = 2;
  cross_orig.target_scope = {"profile-alpha", "https", "evil.example.com", 443};
  auto r_orig = vault.RequestAutofill(cross_orig);
  assert(!r_orig.Allowed());
  assert(r_orig.status == FillStatus::kDeniedCrossOrigin);

  // Missing user gesture for password MUST be denied.
  FillRequest no_gesture = cross_prof;
  no_gesture.request_id = 3;
  no_gesture.target_scope = {"profile-alpha", "https", "app.example.com", 443};
  no_gesture.has_explicit_user_gesture = false;
  auto r_nogest = vault.RequestAutofill(no_gesture);
  assert(!r_nogest.Allowed());
  assert(r_nogest.status == FillStatus::kDeniedMissingUserGesture);

  // Zero gesture token with has_explicit_user_gesture=true MUST still be denied.
  FillRequest zero_token = no_gesture;
  zero_token.request_id = 30;
  zero_token.has_explicit_user_gesture = true;
  zero_token.user_gesture_token = 0;
  auto r_zero_tok = vault.RequestAutofill(zero_token);
  assert(!r_zero_tok.Allowed());
  assert(r_zero_tok.status == FillStatus::kDeniedMissingUserGesture);

  // Hidden, readonly, or cross-origin subframe fields MUST be denied.
  FillRequest hidden_req = no_gesture;
  hidden_req.request_id = 31;
  hidden_req.has_explicit_user_gesture = true;
  hidden_req.user_gesture_token = 88;
  hidden_req.field.is_visible = false;
  assert(vault.RequestAutofill(hidden_req).status == FillStatus::kDeniedFieldNotFillable);

  FillRequest subframe_req = hidden_req;
  subframe_req.request_id = 32;
  subframe_req.field.is_visible = true;
  subframe_req.field.is_cross_origin_subframe = true;
  assert(vault.RequestAutofill(subframe_req).status == FillStatus::kDeniedFieldNotFillable);

  // Insecure HTTP remote origin for sensitive password field MUST be denied.
  FillRequest insecure_req = no_gesture;
  insecure_req.request_id = 33;
  insecure_req.target_scope = remote_http;
  insecure_req.has_explicit_user_gesture = true;
  insecure_req.user_gesture_token = 89;
  assert(vault.RequestAutofill(insecure_req).status == FillStatus::kDeniedInsecureOrigin);

  // Invalid target scope MUST be denied.
  FillRequest bad_scope_req = no_gesture;
  bad_scope_req.request_id = 34;
  bad_scope_req.target_scope = invalid_port;
  assert(vault.RequestAutofill(bad_scope_req).status == FillStatus::kDeniedInvalidScope);

  // Valid same-profile, same-origin, explicit gesture password fill MUST succeed.
  FillRequest ok_req = no_gesture;
  ok_req.request_id = 4;
  ok_req.has_explicit_user_gesture = true;
  ok_req.user_gesture_token = 99;
  auto r_ok = vault.RequestAutofill(ok_req);
  assert(r_ok.Allowed());
  assert(ConstantTimeEquals(r_ok.value.View(), "S3cr3t!Pass#17"));

  // Empty field value in a matching credential MUST return kDeniedEmptyFieldValue.
  CredentialEntry no_otp_entry;
  no_otp_entry.record_id = "cred-alpha-no-otp";
  no_otp_entry.scope = {"profile-alpha", "https", "nootp.example.com", 443};
  no_otp_entry.username = SecureString("bob");
  assert(vault.StoreCredential(std::move(no_otp_entry), 1500));

  FillRequest empty_otp_req = ok_req;
  empty_otp_req.request_id = 35;
  empty_otp_req.target_scope = {"profile-alpha", "https", "nootp.example.com", 443};
  empty_otp_req.field = {"otp_code", "one-time-code", "text"};
  assert(vault.RequestAutofill(empty_otp_req).status == FillStatus::kDeniedEmptyFieldValue);

  // Audit log MUST NOT leak credential values.
  for (const auto& rec : vault.GetAuditLog()) {
    const std::string line = FormatAuditRecord(rec);
    assert(line.find("S3cr3t!Pass#17") == std::string::npos);
    assert(line.find("alice_user") == std::string::npos);
    assert(line.find("482910") == std::string::npos);
  }

  // Volatile secure wipe test (including zero-length no-op).
  char buf[16] = "TopSecretToken!";
  SecureZeroMemory(buf, 0U);
  assert(buf[0] == 'T');
  SecureZeroMemory(buf, sizeof(buf));
  for (char c : buf) {
    assert(c == 0);
  }

  assert(vault.PurgeProfile("profile-nonexistent", 1999) == 0U);
  assert(vault.PurgeProfile("profile-alpha", 2000) == 2U);
  assert(vault.CountForProfile("profile-alpha") == 0U);
}

}  // namespace

int main() {
  TestCursorBiometrics();
  TestAutofillIsolation();
  std::cout << "Prism Wave 14 C++20 tests (#31 cursor_biometrics, #32 autofill_vault) PASSED.\n";
  return 0;
}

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

  const double kNaN = std::numeric_limits<double>::quiet_NaN();
  const double kInf = std::numeric_limits<double>::infinity();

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

  // RNG boundary checks: degenerate uniform, non-finite inputs, zero/negative stddev Gaussian, Bernoulli extremes.
  assert(std::abs(rng1.Uniform(5.0, 5.0) - 5.0) < 1e-12);
  assert(std::abs(rng1.Uniform(5.0, 2.0) - 5.0) < 1e-12);
  assert(std::abs(rng1.Uniform(kNaN, 5.0) - 5.0) < 1e-12);
  assert(std::abs(rng1.Uniform(5.0, kNaN) - 5.0) < 1e-12);
  assert(std::abs(rng1.Uniform(kNaN, kInf) - 0.0) < 1e-12);
  assert(std::abs(rng1.NextGaussian(3.5, 0.0) - 3.5) < 1e-12);
  assert(std::abs(rng1.NextGaussian(3.5, -2.0) - 3.5) < 1e-12);
  assert(std::abs(rng1.NextGaussian(3.5, kNaN) - 3.5) < 1e-12);
  assert(std::isfinite(rng1.NextGaussian(kNaN, 1.0)));
  {
    const double cg_inv = rng1.ClampedGaussian(5.0, 1.0, 10.0, 2.0);
    assert(cg_inv >= 2.0 && cg_inv <= 10.0);
    assert(std::abs(rng1.ClampedGaussian(5.0, 1.0, 3.0, kNaN) - 3.0) < 1e-12);
    assert(std::abs(rng1.ClampedGaussian(5.0, 1.0, kNaN, 7.0) - 7.0) < 1e-12);
    assert(std::abs(rng1.ClampedGaussian(kNaN, 1.0, kNaN, kInf) - 0.0) < 1e-12);
  }
  assert(!rng1.Bernoulli(0.0));
  assert(!rng1.Bernoulli(-0.5));
  assert(!rng1.Bernoulli(kNaN));
  assert(rng1.Bernoulli(1.0));
  assert(rng1.Bernoulli(1.5));

  CursorTrajectoryGenerator traj;
  const double d_short = traj.EstimateFittsDurationMs(50.0, 24.0);
  const double d_long = traj.EstimateFittsDurationMs(800.0, 24.0);
  assert(d_long > d_short);
  assert(std::isfinite(traj.EstimateFittsDurationMs(-10.0, 0.0)));
  assert(std::isfinite(traj.EstimateFittsDurationMs(kNaN, kNaN)));
  assert(std::isfinite(traj.EstimateFittsDurationMs(kInf, -5.0)));
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(kNaN) - 0.0) < 1e-9);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(-0.5) - 0.0) < 1e-9);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(0.0) - 0.0) < 1e-9);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(0.5) - 0.5) < 1e-9);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(1.0) - 1.0) < 1e-9);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(1.5) - 1.0) < 1e-9);

  const Point2D bez_nan = CursorTrajectoryGenerator::EvalCubicBezier(
      {1.0, 2.0}, {3.0, 4.0}, {5.0, 6.0}, {7.0, 8.0}, kNaN);
  assert(std::abs(bez_nan.x - 1.0) < 1e-12 && std::abs(bez_nan.y - 2.0) < 1e-12);
  const Point2D bez_hi = CursorTrajectoryGenerator::EvalCubicBezier(
      {1.0, 2.0}, {3.0, 4.0}, {5.0, 6.0}, {7.0, 8.0}, 2.5);
  assert(std::abs(bez_hi.x - 7.0) < 1e-12 && std::abs(bez_hi.y - 8.0) < 1e-12);

  // Zero-distance and sub-epsilon trajectory boundary checks.
  SessionRng r_zero(12345ULL);
  const auto zero_pts = traj.Generate({100.0, 200.0}, {100.0, 200.0}, r_zero, 75.0, 24.0);
  assert(zero_pts.size() == 1U);
  assert(std::abs(zero_pts[0].x - 100.0) < 1e-9);
  assert(std::abs(zero_pts[0].y - 200.0) < 1e-9);
  assert(std::abs(zero_pts[0].timestamp_ms - 75.0) < 1e-9);
  assert(std::abs(zero_pts[0].velocity_px_per_s - 0.0) < 1e-9);

  const auto sub_eps_pts = traj.Generate({100.0, 200.0}, {100.0 + 1e-8, 200.0}, r_zero, 80.0, 24.0);
  assert(sub_eps_pts.size() == 1U);
  assert(std::abs(sub_eps_pts[0].x - 100.0) < 1e-9);
  assert(std::abs(sub_eps_pts[0].timestamp_ms - 80.0) < 1e-9);
  assert(std::abs(sub_eps_pts[0].velocity_px_per_s - 0.0) < 1e-9);

  // Non-finite start/end/start_time trajectory boundary checks.
  const auto nan_pts = traj.Generate({kNaN, 50.0}, {100.0, kInf}, r_zero, kNaN, 24.0);
  assert(nan_pts.size() == 1U);
  assert(std::isfinite(nan_pts[0].x) && std::isfinite(nan_pts[0].y));
  assert(std::abs(nan_pts[0].x - 0.0) < 1e-12 && std::abs(nan_pts[0].y - 50.0) < 1e-12);
  assert(std::abs(nan_pts[0].timestamp_ms - 0.0) < 1e-12);
  assert(std::abs(nan_pts[0].velocity_px_per_s - 0.0) < 1e-12);

  // Extreme/adversarial TrajectoryConfig must stay bounded in duration and sample count.
  TrajectoryConfig extreme_cfg;
  extreme_cfg.min_duration_ms = -50.0;
  extreme_cfg.max_duration_ms = 1e9;
  extreme_cfg.sample_rate_hz = 1e6;
  extreme_cfg.tremor_amplitude_px = kNaN;
  CursorTrajectoryGenerator extreme_traj(extreme_cfg);
  SessionRng r_extreme(55555ULL);
  const auto extreme_pts = extreme_traj.Generate({0.0, 0.0}, {10000.0, 10000.0}, r_extreme, 10.0, 1.0);
  assert(extreme_pts.size() >= 2U && extreme_pts.size() <= 65536U);
  assert(extreme_pts.back().timestamp_ms - extreme_pts.front().timestamp_ms <= 60000.0 + 1e-6);
  for (std::size_t i = 0; i < extreme_pts.size(); ++i) {
    assert(std::isfinite(extreme_pts[i].x) && std::isfinite(extreme_pts[i].y));
    assert(std::isfinite(extreme_pts[i].timestamp_ms));
    if (i > 0U) {
      assert(extreme_pts[i].timestamp_ms > extreme_pts[i - 1U].timestamp_ms);
    }
  }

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

  // Empty input, non-finite start time, and same-finger release gap bounds.
  SessionRng r_empty_keys(777ULL);
  assert(keys.GenerateSequence("", r_empty_keys, 0.0).empty());

  SessionRng r_nan_keys(778ULL);
  const auto nan_start_evs = keys.GenerateSequence("aaa", r_nan_keys, kNaN);
  assert(nan_start_evs.size() == 3U);
  assert(std::abs(nan_start_evs[0].key_down_ms - 0.0) < 1e-12);
  for (std::size_t i = 1U; i < nan_start_evs.size(); ++i) {
    assert(nan_start_evs[i].key_down_ms >=
           nan_start_evs[i - 1U].key_up_ms + keys.config().min_same_finger_release_gap_ms - 1e-9);
  }

  KeystrokeConfig bad_key_cfg;
  bad_key_cfg.min_iki_ms = 200.0;
  bad_key_cfg.max_iki_ms = 50.0;
  bad_key_cfg.min_dwell_ms = kNaN;
  bad_key_cfg.max_dwell_ms = -10.0;
  KeystrokeCadenceGenerator bad_keys(bad_key_cfg);
  const auto bad_evs = bad_keys.GenerateSequence("ab", r_nan_keys, 10.0);
  assert(bad_evs.size() == 2U);
  assert(std::isfinite(bad_evs[0].key_up_ms) && bad_evs[0].key_up_ms > bad_evs[0].key_down_ms);
  assert(std::isfinite(bad_evs[1].key_down_ms) && bad_evs[1].key_down_ms > bad_evs[0].key_down_ms);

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
  assert(!CoarsenPointerLockDelta(kNaN, 1.0, &qx, &qy));
  assert(!CoarsenPointerLockDelta(1.0, kInf, &qx, &qy));
  assert(!CoarsenPointerLockDelta(-kInf, 1.0, &qx, &qy));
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

  // OriginScope validation & length/syntax caps.
  OriginScope invalid_port{"profile-alpha", "https", "app.example.com", 0};
  assert(!invalid_port.IsValid());
  assert(invalid_port.ToCanonicalOrigin() == "<invalid-origin>");
  OriginScope invalid_host{"profile-alpha", "https", "bad/host", 443};
  assert(!invalid_host.IsValid());
  OriginScope empty_brackets_host{"profile-alpha", "https", "[]", 443};
  assert(!empty_brackets_host.IsValid());
  OriginScope oversized_host{"profile-alpha", "https", std::string(256U, 'a'), 443};
  assert(!oversized_host.IsValid());
  OriginScope oversized_profile{std::string(129U, 'p'), "https", "app.example.com", 443};
  assert(!oversized_profile.IsValid());
  OriginScope delimiter_profile{"prof|bad", "https", "app.example.com", 443};
  assert(!delimiter_profile.IsValid());
  OriginScope invalid_scheme{"profile-alpha", "1https", "app.example.com", 443};
  assert(!invalid_scheme.IsValid());
  OriginScope oversized_scheme{"profile-alpha", std::string(33U, 'a'), "app.example.com", 443};
  assert(!oversized_scheme.IsValid());
  OriginScope loopback_http{"profile-alpha", "http", "localhost", 8080};
  assert(loopback_http.IsValid());
  assert(IsTrustworthyOrigin(loopback_http));
  OriginScope remote_http{"profile-alpha", "http", "insecure.example.com", 80};
  assert(remote_http.IsValid());
  assert(!IsTrustworthyOrigin(remote_http));

  AutofillIsolationVault vault;

  // Invalid record_id, delimiter record_id, oversized record_id, or oversized field bytes (>16384B) must be rejected.
  CredentialEntry bad_entry;
  bad_entry.record_id = "";
  bad_entry.scope = {"profile-alpha", "https", "app.example.com", 443};
  assert(!vault.StoreCredential(std::move(bad_entry), 900));

  CredentialEntry delim_rec;
  delim_rec.record_id = "cred=bad|id";
  delim_rec.scope = {"profile-alpha", "https", "app.example.com", 443};
  assert(!vault.StoreCredential(std::move(delim_rec), 901));

  CredentialEntry oversized_rec;
  oversized_rec.record_id = std::string(129U, 'r');
  oversized_rec.scope = {"profile-alpha", "https", "app.example.com", 443};
  assert(!vault.StoreCredential(std::move(oversized_rec), 902));

  CredentialEntry oversized_pw;
  oversized_pw.record_id = "cred-oversized-pw";
  oversized_pw.scope = {"profile-alpha", "https", "cap.example.com", 443};
  oversized_pw.password = SecureString(std::string(16385U, 'x'));
  assert(!vault.StoreCredential(std::move(oversized_pw), 903));

  CredentialEntry oversized_user;
  oversized_user.record_id = "cred-oversized-user";
  oversized_user.scope = {"profile-alpha", "https", "cap.example.com", 443};
  oversized_user.username = SecureString(std::string(16385U, 'u'));
  assert(!vault.StoreCredential(std::move(oversized_user), 904));

  // Exact 16384-byte credential field cap MUST be accepted and then removable.
  CredentialEntry exact_cap;
  exact_cap.record_id = "cred-exact-cap";
  exact_cap.scope = {"profile-alpha", "https", "cap.example.com", 443};
  exact_cap.password = SecureString(std::string(16384U, 'z'));
  assert(vault.StoreCredential(std::move(exact_cap), 905));
  assert(vault.RemoveCredential("profile-alpha", "cred-exact-cap", 906));
  assert(!vault.RemoveCredential("", "cred-exact-cap", 907));
  assert(!vault.RemoveCredential("profile-alpha", "cred-exact-cap", 908));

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

  // Audit cap enforcement: max_audit_entries == 0 clamps to 1; small cap evicts oldest entries.
  {
    IsolationPolicy zero_audit_policy;
    zero_audit_policy.max_audit_entries = 0U;
    AutofillIsolationVault clamped_vault(zero_audit_policy);
    for (int i = 0; i < 4; ++i) {
      CredentialEntry ce;
      ce.record_id = "zero-cap-" + std::to_string(i);
      ce.scope = {"profile-cap", "https", "cap.example.com", 443};
      ce.username = SecureString("user");
      assert(clamped_vault.StoreCredential(std::move(ce), 3000 + i));
    }
    const auto clamped_log = clamped_vault.GetAuditLog();
    assert(clamped_log.size() == 1U);
    assert(clamped_log[0].record_id == "zero-cap-3");

    IsolationPolicy small_audit_policy;
    small_audit_policy.max_audit_entries = 4U;
    AutofillIsolationVault ring_vault(small_audit_policy);
    for (int i = 0; i < 10; ++i) {
      CredentialEntry ce;
      ce.record_id = "ring-" + std::to_string(i);
      ce.scope = {"profile-ring", "https", "ring.example.com", 443};
      ce.username = SecureString("user");
      assert(ring_vault.StoreCredential(std::move(ce), 4000 + i));
    }
    const auto ring_log = ring_vault.GetAuditLog();
    assert(ring_log.size() == 4U);
    assert(ring_log.front().record_id == "ring-6");
    assert(ring_log.back().record_id == "ring-9");
    for (std::size_t i = 1U; i < ring_log.size(); ++i) {
      assert(ring_log[i].sequence_id > ring_log[i - 1U].sequence_id);
    }
    ring_vault.ClearAuditLog();
    assert(ring_vault.GetAuditLog().empty());
    ring_vault.PurgeAll();
    assert(ring_vault.CountForProfile("profile-ring") == 0U);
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

// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Tamper-Evident SHA-256 Hash-Chained Audit Ledger

#include "audit_ledger.h"
#include "crypto_vault.h"

#include "platform_compat.h"

#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#else
#include <fstream>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <limits>
#include <string_view>
#include <utility>

namespace prismd {

namespace {

constexpr const char* kGenesisHash = "GENESIS";
constexpr std::size_t kSha256HexLength = 64;
constexpr std::size_t kExpectedFieldCount = 6;
constexpr std::size_t kMaxTimestampBytes = 64;
constexpr std::size_t kMaxFieldBytes = 64 * 1024;
constexpr std::size_t kMaxLogLineBytes = 256 * 1024;
constexpr std::uintmax_t kMaxLedgerFileBytes =
    64ULL * 1024ULL * 1024ULL;  // 64 MiB
constexpr std::size_t kMaxLedgerEntries = 1000000;
constexpr int kMaxTempFileAttempts = 16;

std::atomic<uint64_t> g_temp_file_seq{0};

bool HasEmbeddedNul(const std::filesystem::path& path) noexcept {
  return path.native().find('\0') != std::filesystem::path::string_type::npos;
}

class ScopedEntryRollback {
 public:
  explicit ScopedEntryRollback(std::vector<AuditEntry>& entries) noexcept
      : entries_(entries) {}

  ~ScopedEntryRollback() {
    if (armed_ && !entries_.empty()) {
      entries_.pop_back();
    }
  }

  ScopedEntryRollback(const ScopedEntryRollback&) = delete;
  ScopedEntryRollback& operator=(const ScopedEntryRollback&) = delete;

  void Commit() noexcept { armed_ = false; }

 private:
  std::vector<AuditEntry>& entries_;
  bool armed_ = true;
};

#if !defined(_WIN32)
class ScopedFd {
 public:
  explicit ScopedFd(int fd = -1) noexcept : fd_(fd) {}
  ~ScopedFd() { Reset(); }

  ScopedFd(const ScopedFd&) = delete;
  ScopedFd& operator=(const ScopedFd&) = delete;

  int get() const noexcept { return fd_; }
  bool valid() const noexcept { return fd_ >= 0; }

  int Release() noexcept {
    const int fd = fd_;
    fd_ = -1;
    return fd;
  }

  void Reset(int new_fd = -1) noexcept {
    if (fd_ == new_fd) {
      return;
    }
    if (fd_ >= 0) {
      ::close(fd_);
    }
    fd_ = new_fd;
  }

 private:
  int fd_ = -1;
};

class ScopedTempFile {
 public:
  ScopedTempFile(int dir_fd, const std::string& name, ScopedFd& fd) noexcept
      : dir_fd_(dir_fd), name_(name), fd_(fd) {}

  ~ScopedTempFile() {
    if (armed_) {
      fd_.Reset();
      if (dir_fd_ >= 0 && !name_.empty()) {
        ::unlinkat(dir_fd_, name_.c_str(), 0);
      }
    }
  }

  ScopedTempFile(const ScopedTempFile&) = delete;
  ScopedTempFile& operator=(const ScopedTempFile&) = delete;

  void Disarm() noexcept { armed_ = false; }

 private:
  int dir_fd_ = -1;
  const std::string& name_;
  ScopedFd& fd_;
  bool armed_ = true;
};

bool IsSafeSingleFilename(std::string_view name) noexcept {
  if (name.empty() || name == "." || name == "..") {
    return false;
  }
  for (char c : name) {
    if (c == '/' || c == '\0') {
      return false;
    }
  }
  return true;
}

int OpenNoEintr(const char* path, int flags, mode_t mode = 0) noexcept {
  int fd = -1;
  do {
    fd = ::open(path, flags, mode);
  } while (fd < 0 && errno == EINTR);
  return fd;
}

int OpenAtNoEintr(int dir_fd,
                  const char* name,
                  int flags,
                  mode_t mode = 0) noexcept {
  int fd = -1;
  do {
    fd = ::openat(dir_fd, name, flags, mode);
  } while (fd < 0 && errno == EINTR);
  return fd;
}

int FchmodNoEintr(int fd, mode_t mode) noexcept {
  int rc = 0;
  do {
    rc = ::fchmod(fd, mode);
  } while (rc != 0 && errno == EINTR);
  return rc;
}

int FsyncNoEintr(int fd) noexcept {
  int rc = 0;
  do {
    rc = ::fsync(fd);
  } while (rc != 0 && errno == EINTR);
  return rc;
}

bool OpenPinnedDirectory(const std::filesystem::path& dir, ScopedFd& out_fd) {
  out_fd.Reset();
  if (dir.empty() || HasEmbeddedNul(dir)) {
    return false;
  }
  ScopedFd fd(OpenNoEintr(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
  if (!fd.valid()) {
    return false;
  }
  struct stat st {};
  if (::fstat(fd.get(), &st) != 0 || !S_ISDIR(st.st_mode)) {
    return false;
  }
  out_fd.Reset(fd.Release());
  return true;
}

bool IsTargetAbsentOrRegularAt(int dir_fd, const std::string& filename) {
  struct stat st {};
  if (::fstatat(dir_fd, filename.c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0) {
    return errno == ENOENT;
  }
  return S_ISREG(st.st_mode);
}

bool OpenLogFilePinned(int dir_fd,
                       const std::string& filename,
                       ScopedFd& out_fd,
                       bool& out_not_found) {
  out_fd.Reset();
  out_not_found = false;
  if (!IsSafeSingleFilename(filename)) {
    return false;
  }

  // Open relative to pinned directory fd without following symlinks and
  // without blocking on FIFOs/devices to eliminate TOCTOU races.
  ScopedFd fd(OpenAtNoEintr(dir_fd, filename.c_str(),
                            O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK));
  if (!fd.valid()) {
    if (errno == ENOENT) {
      out_not_found = true;
      return true;
    }
    return false;
  }

  struct stat st {};
  if (::fstat(fd.get(), &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 0) {
    return false;
  }
  out_fd.Reset(fd.Release());
  return true;
}

#endif  // !defined(_WIN32)

bool IsControlByte(unsigned char uc) noexcept {
  return uc < 0x20U || uc == 0x7FU;
}

bool HasDisallowedControlChar(std::string_view input) noexcept {
  for (char c : input) {
    if (IsControlByte(static_cast<unsigned char>(c))) {
      return true;
    }
  }
  return false;
}

bool IsAsciiDigit(char c) noexcept {
  return c >= '0' && c <= '9';
}

bool ParseFixedDigits(std::string_view sv,
                      std::size_t pos,
                      std::size_t count,
                      int& out) noexcept {
  if (pos + count > sv.size()) {
    return false;
  }
  int value = 0;
  for (std::size_t i = 0; i < count; ++i) {
    const char c = sv[pos + i];
    if (!IsAsciiDigit(c)) {
      return false;
    }
    value = value * 10 + (c - '0');
  }
  out = value;
  return true;
}

int DaysInMonth(int year, int month) noexcept {
  static constexpr std::array<int, 12> kDays = {
      31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month < 1 || month > 12) {
    return 0;
  }
  if (month == 2) {
    const bool is_leap =
        (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    return is_leap ? 29 : 28;
  }
  return kDays[static_cast<std::size_t>(month - 1)];
}

// Validates RFC 3339 / ISO-8601 timestamps:
// YYYY-MM-DDTHH:MM:SS(.frac)?(Z|[+-]HH:MM)
bool IsValidRfc3339Timestamp(std::string_view ts) noexcept {
  if (ts.size() < 20 || ts.size() > kMaxTimestampBytes) {
    return false;
  }
  int year = 0;
  int month = 0;
  int day = 0;
  int hour = 0;
  int minute = 0;
  int second = 0;
  if (!ParseFixedDigits(ts, 0, 4, year) || ts[4] != '-' ||
      !ParseFixedDigits(ts, 5, 2, month) || ts[7] != '-' ||
      !ParseFixedDigits(ts, 8, 2, day) ||
      (ts[10] != 'T' && ts[10] != 't') ||
      !ParseFixedDigits(ts, 11, 2, hour) || ts[13] != ':' ||
      !ParseFixedDigits(ts, 14, 2, minute) || ts[16] != ':' ||
      !ParseFixedDigits(ts, 17, 2, second)) {
    return false;
  }
  const int max_day = DaysInMonth(year, month);
  if (max_day == 0 || day < 1 || day > max_day) {
    return false;
  }
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 ||
      second > 60) {
    return false;
  }

  std::size_t pos = 19;
  if (pos < ts.size() && ts[pos] == '.') {
    ++pos;
    const std::size_t frac_start = pos;
    while (pos < ts.size() && IsAsciiDigit(ts[pos])) {
      ++pos;
    }
    if (pos == frac_start) {
      return false;
    }
  }

  if (pos >= ts.size()) {
    return false;
  }
  if (ts[pos] == 'Z' || ts[pos] == 'z') {
    return pos + 1 == ts.size();
  }
  if (ts[pos] == '+' || ts[pos] == '-') {
    int tz_hour = 0;
    int tz_min = 0;
    if (pos + 6 != ts.size() || !ParseFixedDigits(ts, pos + 1, 2, tz_hour) ||
        ts[pos + 3] != ':' || !ParseFixedDigits(ts, pos + 4, 2, tz_min)) {
      return false;
    }
    return tz_hour >= 0 && tz_hour <= 23 && tz_min >= 0 && tz_min <= 59;
  }
  return false;
}

bool IsUtf8Continuation(unsigned char b) noexcept {
  return (b & 0xC0U) == 0x80U;
}

// Returns the valid UTF-8 sequence length (2, 3, or 4) starting at `pos` for a
// non-ASCII lead byte, or 0 if the byte sequence is ill-formed per RFC 3629.
std::size_t ValidUtf8MultiByteLen(std::string_view input,
                                  std::size_t pos) noexcept {
  if (pos >= input.size()) {
    return 0;
  }
  const unsigned char b0 = static_cast<unsigned char>(input[pos]);
  if (b0 >= 0xC2U && b0 <= 0xDFU) {
    if (pos + 1 < input.size() &&
        IsUtf8Continuation(static_cast<unsigned char>(input[pos + 1]))) {
      return 2;
    }
    return 0;
  }
  if (b0 >= 0xE0U && b0 <= 0xEFU) {
    if (pos + 2 >= input.size()) {
      return 0;
    }
    const unsigned char b1 = static_cast<unsigned char>(input[pos + 1]);
    const unsigned char b2 = static_cast<unsigned char>(input[pos + 2]);
    if (!IsUtf8Continuation(b2)) {
      return 0;
    }
    if (b0 == 0xE0U) {
      return (b1 >= 0xA0U && b1 <= 0xBFU) ? 3 : 0;
    }
    if (b0 == 0xEDU) {
      // Reject UTF-16 surrogate halves U+D800..U+DFFF.
      return (b1 >= 0x80U && b1 <= 0x9FU) ? 3 : 0;
    }
    return IsUtf8Continuation(b1) ? 3 : 0;
  }
  if (b0 >= 0xF0U && b0 <= 0xF4U) {
    if (pos + 3 >= input.size()) {
      return 0;
    }
    const unsigned char b1 = static_cast<unsigned char>(input[pos + 1]);
    const unsigned char b2 = static_cast<unsigned char>(input[pos + 2]);
    const unsigned char b3 = static_cast<unsigned char>(input[pos + 3]);
    if (!IsUtf8Continuation(b2) || !IsUtf8Continuation(b3)) {
      return 0;
    }
    if (b0 == 0xF0U) {
      return (b1 >= 0x90U && b1 <= 0xBFU) ? 4 : 0;
    }
    if (b0 == 0xF4U) {
      return (b1 >= 0x80U && b1 <= 0x8FU) ? 4 : 0;
    }
    return IsUtf8Continuation(b1) ? 4 : 0;
  }
  return 0;
}

bool IsValidSha256Hex(std::string_view s) noexcept {
  if (s.size() != kSha256HexLength) {
    return false;
  }
  for (char c : s) {
    const bool is_digit = (c >= '0' && c <= '9');
    const bool is_lower_hex = (c >= 'a' && c <= 'f');
    if (!is_digit && !is_lower_hex) {
      return false;
    }
  }
  return true;
}

bool ConstantTimeEquals(std::string_view lhs, std::string_view rhs) noexcept {
  if (lhs.size() != rhs.size()) {
    return false;
  }
  unsigned char diff = 0;
  for (std::size_t i = 0; i < lhs.size(); ++i) {
    diff = static_cast<unsigned char>(diff |
        (static_cast<unsigned char>(lhs[i]) ^ static_cast<unsigned char>(rhs[i])));
  }
  return diff == 0;
}

bool EntriesEqual(const AuditEntry& lhs, const AuditEntry& rhs) noexcept {
  return lhs.seq == rhs.seq && lhs.timestamp_utc == rhs.timestamp_utc &&
         lhs.event == rhs.event && lhs.detail == rhs.detail &&
         ConstantTimeEquals(lhs.prev_hash, rhs.prev_hash) &&
         ConstantTimeEquals(lhs.hash, rhs.hash);
}

bool HasValidEntryFields(const AuditEntry& entry) noexcept {
  if (entry.seq == 0) {
    return false;
  }
  if (!IsValidRfc3339Timestamp(entry.timestamp_utc)) {
    return false;
  }
  if (entry.event.size() > kMaxFieldBytes ||
      HasDisallowedControlChar(entry.event)) {
    return false;
  }
  if (entry.detail.size() > kMaxFieldBytes ||
      HasDisallowedControlChar(entry.detail)) {
    return false;
  }
  const bool prev_is_genesis =
      (entry.seq == 1 && ConstantTimeEquals(entry.prev_hash, kGenesisHash));
  if (!prev_is_genesis && !IsValidSha256Hex(entry.prev_hash)) {
    return false;
  }
  return IsValidSha256Hex(entry.hash);
}

std::string FormatUint64Canonical(uint64_t value) {
  std::array<char, 32> buf{};
  const auto [ptr, ec] =
      std::to_chars(buf.data(), buf.data() + buf.size(), value);
  if (ec != std::errc{}) {
    return std::to_string(value);
  }
  return std::string(buf.data(), static_cast<std::size_t>(ptr - buf.data()));
}

std::string NowIsoUtc() {
  const auto now = std::chrono::system_clock::now();
  const std::time_t tt = std::chrono::system_clock::to_time_t(now);
  std::tm gmt{};
  if (!prismd::platform::GmTimeUtc(tt, &gmt)) {
    return "1970-01-01T00:00:00Z";
  }
  char buf[80];
  const int n = std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
                              gmt.tm_year + 1900, gmt.tm_mon + 1, gmt.tm_mday,
                              gmt.tm_hour, gmt.tm_min, gmt.tm_sec);
  if (n <= 0 || static_cast<std::size_t>(n) >= sizeof(buf)) {
    return "1970-01-01T00:00:00Z";
  }
  return std::string(buf, static_cast<std::size_t>(n));
}

std::string SanitizeField(std::string_view input) {
  std::size_t bounded_len = std::min(input.size(), kMaxFieldBytes);
  // Avoid splitting a valid multi-byte UTF-8 sequence across the truncation
  // boundary when input exceeds kMaxFieldBytes.
  if (input.size() > kMaxFieldBytes &&
      IsUtf8Continuation(static_cast<unsigned char>(input[bounded_len]))) {
    std::size_t back = 1;
    while (back < 4 && back <= bounded_len &&
           IsUtf8Continuation(
               static_cast<unsigned char>(input[bounded_len - back]))) {
      ++back;
    }
    if (back <= bounded_len && back <= 3) {
      const std::size_t seq_start = bounded_len - back;
      const std::size_t seq_len = ValidUtf8MultiByteLen(input, seq_start);
      if (seq_len > back) {
        bounded_len = seq_start;
      }
    }
  }

  std::string out;
  out.reserve(bounded_len);
  for (std::size_t i = 0; i < bounded_len; ++i) {
    const unsigned char uc = static_cast<unsigned char>(input[i]);
    if (IsControlByte(uc)) {
      out.push_back(' ');
    } else {
      out.push_back(static_cast<char>(uc));
    }
  }
  return out;
}

std::string ComputeEntryHash(uint64_t seq,
                             const std::string& timestamp_utc,
                             const std::string& event,
                             const std::string& detail,
                             const std::string& prev_hash) {
  const std::string seq_str = FormatUint64Canonical(seq);
  std::string payload;
  const std::size_t max_reserve =
      static_cast<std::size_t>(kMaxLedgerFileBytes);
  std::size_t needed = 4;
  auto add_clamped = [&](std::size_t n) {
    needed = (n >= max_reserve - needed) ? max_reserve : (needed + n);
  };
  add_clamped(prev_hash.size());
  add_clamped(seq_str.size());
  add_clamped(timestamp_utc.size());
  add_clamped(event.size());
  add_clamped(detail.size());
  payload.reserve(needed);

  payload.append(prev_hash);
  payload.push_back('|');
  payload.append(seq_str);
  payload.push_back('|');
  payload.append(timestamp_utc);
  payload.push_back('|');
  payload.append(event);
  payload.push_back('|');
  payload.append(detail);
  return Sha256Hex(payload);
}

bool ParseLogLine(std::string_view line, AuditEntry& out) {
  if (line.empty() || line.size() > kMaxLogLineBytes) {
    return false;
  }

  std::array<std::string_view, kExpectedFieldCount> fields{};
  std::size_t start = 0;
  for (std::size_t idx = 0; idx < kExpectedFieldCount - 1; ++idx) {
    const std::size_t pos = line.find('\t', start);
    if (pos == std::string_view::npos) {
      return false;
    }
    fields[idx] = line.substr(start, pos - start);
    start = pos + 1;
  }
  const std::string_view tail = line.substr(start);
  if (tail.find('\t') != std::string_view::npos) {
    return false;
  }
  fields[kExpectedFieldCount - 1] = tail;

  // Reject empty or non-canonical (leading-zero) sequence numbers.
  if (fields[0].empty() || fields[0].front() == '0') {
    return false;
  }
  uint64_t parsed_seq = 0;
  const char* seq_begin = fields[0].data();
  const char* seq_end = seq_begin + fields[0].size();
  const auto [ptr, ec] = std::from_chars(seq_begin, seq_end, parsed_seq);
  if (ec != std::errc{} || ptr != seq_end || parsed_seq == 0) {
    return false;
  }

  if (!IsValidRfc3339Timestamp(fields[1])) {
    return false;
  }
  if (fields[2].size() > kMaxFieldBytes ||
      HasDisallowedControlChar(fields[2])) {
    return false;
  }
  if (fields[3].size() > kMaxFieldBytes ||
      HasDisallowedControlChar(fields[3])) {
    return false;
  }

  const bool prev_is_genesis = (parsed_seq == 1 && fields[4] == kGenesisHash);
  if (!prev_is_genesis && !IsValidSha256Hex(fields[4])) {
    return false;
  }
  if (!IsValidSha256Hex(fields[5])) {
    return false;
  }

  out.seq = parsed_seq;
  out.timestamp_utc = std::string(fields[1]);
  out.event = std::string(fields[2]);
  out.detail = std::string(fields[3]);
  out.prev_hash = std::string(fields[4]);
  out.hash = std::string(fields[5]);
  return true;
}

#if !defined(_WIN32)
bool ParseLogFileFromFd(int fd, std::vector<AuditEntry>& out_entries) {
  out_entries.clear();
  if (fd < 0) {
    return false;
  }

  struct stat st {};
  if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 0) {
    return false;
  }
  const std::uintmax_t expected_size = static_cast<std::uintmax_t>(st.st_size);
  if (expected_size > kMaxLedgerFileBytes) {
    return false;
  }

  std::array<char, 8192> chunk{};
  std::string current_line;
  std::uintmax_t total_read = 0;

  for (;;) {
    const ssize_t nread = ::read(fd, chunk.data(), chunk.size());
    if (nread < 0) {
      if (errno == EINTR) {
        continue;
      }
      out_entries.clear();
      return false;
    }
    if (nread == 0) {
      break;
    }

    const std::size_t n = static_cast<std::size_t>(nread);
    if (n > kMaxLedgerFileBytes - total_read) {
      out_entries.clear();
      return false;
    }
    total_read += n;

    std::size_t offset = 0;
    while (offset < n) {
      const char* nl = static_cast<const char*>(
          std::memchr(chunk.data() + offset, '\n', n - offset));
      if (nl == nullptr) {
        const std::size_t rem = n - offset;
        if (rem > kMaxLogLineBytes - current_line.size()) {
          out_entries.clear();
          return false;
        }
        current_line.append(chunk.data() + offset, rem);
        break;
      }

      const std::size_t seg_len =
          static_cast<std::size_t>(nl - (chunk.data() + offset));
      if (seg_len > kMaxLogLineBytes - current_line.size()) {
        out_entries.clear();
        return false;
      }
      current_line.append(chunk.data() + offset, seg_len);
      offset += seg_len + 1;

      if (out_entries.size() >= kMaxLedgerEntries) {
        out_entries.clear();
        return false;
      }

      AuditEntry entry{};
      if (!ParseLogLine(current_line, entry)) {
        out_entries.clear();
        return false;
      }
      out_entries.push_back(std::move(entry));
      current_line.clear();
    }
  }

  // Reject concurrent size drift during read or truncated trailing line missing
  // its terminating newline.
  if (total_read != expected_size || !current_line.empty()) {
    out_entries.clear();
    return false;
  }

  return true;
}

#else
bool LoadLedgerFileWin32(const std::filesystem::path& path,
                         std::vector<AuditEntry>& out_entries,
                         bool& exists_out) {
  out_entries.clear();
  std::error_code ec;
  if (!std::filesystem::exists(path, ec)) {
    exists_out = false;
    return true;
  }
  exists_out = true;
  if (std::filesystem::is_symlink(path, ec) ||
      !std::filesystem::is_regular_file(path, ec)) {
    return false;
  }
  const auto sz = std::filesystem::file_size(path, ec);
  if (ec || sz > kMaxLedgerFileBytes) {
    return false;
  }
  std::ifstream in(path, std::ios::binary);
  if (!in.is_open()) {
    return false;
  }
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (line.empty()) {
      continue;
    }
    if (line.size() > kMaxLogLineBytes || out_entries.size() >= kMaxLedgerEntries) {
      out_entries.clear();
      return false;
    }
    AuditEntry entry;
    if (!ParseLogLine(line, entry)) {
      out_entries.clear();
      return false;
    }
    out_entries.push_back(std::move(entry));
  }
  return true;
}
#endif  // !defined(_WIN32)

bool VerifyEntriesChain(const std::vector<AuditEntry>& entries) {
  if (entries.size() > kMaxLedgerEntries) {
    return false;
  }
  std::string expected_prev = kGenesisHash;
  uint64_t expected_seq = 1;
  bool seq_exhausted = false;
  for (const auto& entry : entries) {
    if (seq_exhausted || entry.seq != expected_seq) {
      return false;
    }
    if (!HasValidEntryFields(entry)) {
      return false;
    }
    if (!ConstantTimeEquals(entry.prev_hash, expected_prev)) {
      return false;
    }
    const std::string expected_hash = ComputeEntryHash(
        entry.seq, entry.timestamp_utc, entry.event, entry.detail,
        entry.prev_hash);
    if (!IsValidSha256Hex(expected_hash) ||
        !ConstantTimeEquals(entry.hash, expected_hash)) {
      return false;
    }
    expected_prev = entry.hash;
    if (expected_seq == std::numeric_limits<uint64_t>::max()) {
      seq_exhausted = true;
    } else {
      ++expected_seq;
    }
  }
  return true;
}

#if !defined(_WIN32)
bool AtomicWriteFile(const std::filesystem::path& target,
                     const std::filesystem::path& parent_dir,
                     const std::string& content) {
  if (content.size() > kMaxLedgerFileBytes || target.empty() ||
      HasEmbeddedNul(target)) {
    return false;
  }

  const std::string target_name = target.filename().string();
  if (!IsSafeSingleFilename(target_name)) {
    return false;
  }

  // Pin parent directory fd upfront to reject missing/non-directory parents
  // and eliminate parent path-swap TOCTOU races.
  ScopedFd dir_fd;
  if (!OpenPinnedDirectory(parent_dir, dir_fd)) {
    return false;
  }

  // Refuse to overwrite a symlink or non-regular file at the target path.
  if (!IsTargetAbsentOrRegularAt(dir_fd.get(), target_name)) {
    return false;
  }

  std::string tmp_name;
  ScopedFd fd;
  const long long pid = static_cast<long long>(::getpid());
  for (int attempt = 0; attempt < kMaxTempFileAttempts; ++attempt) {
    const uint64_t seq = g_temp_file_seq.fetch_add(1, std::memory_order_relaxed);
    tmp_name =
        target_name + ".tmp." + std::to_string(pid) + "." + std::to_string(seq);
    const int opened = OpenAtNoEintr(
        dir_fd.get(), tmp_name.c_str(),
        O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (opened >= 0) {
      fd.Reset(opened);
      break;
    }
    if (errno != EEXIST) {
      return false;
    }
  }
  if (!fd.valid()) {
    return false;
  }

  // Guarantees zero fd leaks and zero orphan temp files on any early return
  // or exception prior to atomic renameat().
  ScopedTempFile tmp_guard(dir_fd.get(), tmp_name, fd);

  struct stat tmp_st {};
  if (::fstat(fd.get(), &tmp_st) != 0 || !S_ISREG(tmp_st.st_mode) ||
      FchmodNoEintr(fd.get(), 0600) != 0) {
    return false;
  }

  const char* ptr = content.data();
  std::size_t remaining = content.size();
  while (remaining > 0) {
    const ssize_t written = ::write(fd.get(), ptr, remaining);
    if (written <= 0) {
      if (written < 0 && errno == EINTR) {
        continue;
      }
      return false;
    }
    ptr += written;
    remaining -= static_cast<std::size_t>(written);
  }

  const int sync_rc = FsyncNoEintr(fd.get());
  const int raw_fd = fd.Release();
  const int close_rc = ::close(raw_fd);
  if (sync_rc != 0 || close_rc != 0) {
    return false;
  }

  // Re-verify target is still absent or regular immediately before renameat.
  if (!IsTargetAbsentOrRegularAt(dir_fd.get(), target_name) ||
      ::renameat(dir_fd.get(), tmp_name.c_str(), dir_fd.get(),
                 target_name.c_str()) != 0) {
    return false;
  }
  tmp_guard.Disarm();

  // Flush parent directory metadata for crash-durable atomic rename.
  FsyncNoEintr(dir_fd.get());
  return true;
}

#else
bool AtomicWriteFile(const std::filesystem::path& target,
                     const std::string& content) {
  std::filesystem::path tmp = target;
  tmp += ".tmp." + std::to_string(prismd::platform::GetCurrentPid());
  return prismd::platform::WriteFileDurable(tmp, target, content, false);
}
#endif  // !defined(_WIN32)

}  // namespace

AuditLedger::AuditLedger(std::filesystem::path data_dir)
    : data_dir_(std::move(data_dir)),
      log_file_((data_dir_.empty() || HasEmbeddedNul(data_dir_))
                    ? std::filesystem::path{}
                    : (data_dir_ / "audit_ledger.log")) {
  if (!data_dir_.empty() && !HasEmbeddedNul(data_dir_)) {
    std::error_code ec;
    std::filesystem::create_directories(data_dir_, ec);
  }
  std::lock_guard<std::mutex> lock(mu_);
  LoadLocked();
}

std::string AuditLedger::EscapeJsonString(std::string_view input) {
  static constexpr std::array<char, 16> kHex = {
      '0', '1', '2', '3', '4', '5', '6', '7',
      '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};

  std::string out;
  if (input.size() <= std::numeric_limits<std::size_t>::max() - 8) {
    out.reserve(input.size() + 8);
  }

  for (std::size_t i = 0; i < input.size(); ++i) {
    const unsigned char uc = static_cast<unsigned char>(input[i]);
    if (uc < 0x80U) {
      switch (uc) {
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
          if (IsControlByte(uc)) {
            out.append("\\u00");
            out.push_back(kHex[(uc >> 4) & 0x0FU]);
            out.push_back(kHex[uc & 0x0FU]);
          } else {
            out.push_back(static_cast<char>(uc));
          }
          break;
      }
      continue;
    }

    const std::size_t seq_len = ValidUtf8MultiByteLen(input, i);
    if (seq_len == 0) {
      // Replace any ill-formed UTF-8 byte (lone continuation, overlong,
      // UTF-16 surrogate, >U+10FFFF, or truncated tail) with U+FFFD escape.
      out.append("\\ufffd");
      continue;
    }

    // Escape C1 control characters U+0080..U+009F (C2 80 .. C2 9F).
    if (seq_len == 2 && uc == 0xC2U) {
      const unsigned char b1 = static_cast<unsigned char>(input[i + 1]);
      if (b1 >= 0x80U && b1 <= 0x9FU) {
        out.append("\\u00");
        out.push_back(kHex[(b1 >> 4) & 0x0FU]);
        out.push_back(kHex[b1 & 0x0FU]);
        i += 1;
        continue;
      }
    }

    // Escape UTF-8 U+2028 (E2 80 A8) and U+2029 (E2 80 A9) for JS/JSON
    // line-terminator safety.
    if (seq_len == 3 && uc == 0xE2U &&
        static_cast<unsigned char>(input[i + 1]) == 0x80U) {
      const unsigned char b2 = static_cast<unsigned char>(input[i + 2]);
      if (b2 == 0xA8U) {
        out.append("\\u2028");
        i += 2;
        continue;
      }
      if (b2 == 0xA9U) {
        out.append("\\u2029");
        i += 2;
        continue;
      }
    }

    out.append(input.data() + i, seq_len);
    i += seq_len - 1;
  }
  return out;
}

std::string AuditLedger::FormatEntryJson(const AuditEntry& entry) {
  std::string out;
  const std::size_t max_reserve =
      static_cast<std::size_t>(kMaxLedgerFileBytes);
  std::size_t needed = 128;
  auto add_clamped = [&](std::size_t n) {
    needed = (n >= max_reserve - needed) ? max_reserve : (needed + n);
  };
  add_clamped(entry.timestamp_utc.size());
  add_clamped(entry.event.size());
  add_clamped(entry.detail.size());
  add_clamped(entry.prev_hash.size());
  add_clamped(entry.hash.size());
  out.reserve(needed);

  out.append("{\"seq\":");
  out.append(FormatUint64Canonical(entry.seq));
  out.append(",\"timestamp_utc\":\"");
  out.append(EscapeJsonString(entry.timestamp_utc));
  out.append("\",\"event\":\"");
  out.append(EscapeJsonString(entry.event));
  out.append("\",\"detail\":\"");
  out.append(EscapeJsonString(entry.detail));
  out.append("\",\"prev_hash\":\"");
  out.append(EscapeJsonString(entry.prev_hash));
  out.append("\",\"hash\":\"");
  out.append(EscapeJsonString(entry.hash));
  out.append("\"}");
  return out;
}

void AuditLedger::LoadLocked() {
#if defined(_WIN32)
  entries_.clear();
  load_corrupted_ = false;
  chain_broken_ = false;
  bool exists = false;
  if (!LoadLedgerFileWin32(log_file_, entries_, exists)) {
    entries_.clear();
    load_corrupted_ = true;
    chain_broken_ = true;
    return;
  }
  if (!exists) {
    return;
  }
  if (!VerifyEntriesChain(entries_)) {
    chain_broken_ = true;
  }
#else
  entries_.clear();
  load_corrupted_ = false;
  chain_broken_ = false;

  if (data_dir_.empty() || log_file_.empty() || HasEmbeddedNul(data_dir_) ||
      HasEmbeddedNul(log_file_)) {
    load_corrupted_ = true;
    return;
  }

  ScopedFd dir_fd;
  if (!OpenPinnedDirectory(data_dir_, dir_fd)) {
    load_corrupted_ = true;
    return;
  }

  ScopedFd file_fd;
  bool not_found = false;
  if (!OpenLogFilePinned(dir_fd.get(), log_file_.filename().string(), file_fd,
                         not_found)) {
    load_corrupted_ = true;
    return;
  }
  if (not_found) {
    return;
  }
  if (!ParseLogFileFromFd(file_fd.get(), entries_)) {
    entries_.clear();
    load_corrupted_ = true;
    return;
  }
  // Keep forensically parsed entries available for Tail() inspection, while
  // blocking further Append() mutations onto a tampered hash chain.
  if (!VerifyEntriesChain(entries_)) {
    chain_broken_ = true;
  }
#endif
}

bool AuditLedger::PersistLocked() const {
  if (data_dir_.empty() || log_file_.empty() || HasEmbeddedNul(data_dir_) ||
      HasEmbeddedNul(log_file_) || entries_.size() > kMaxLedgerEntries) {
    return false;
  }

  const std::size_t max_bytes = static_cast<std::size_t>(kMaxLedgerFileBytes);
  std::size_t estimated_bytes = 0;
  for (const auto& entry : entries_) {
    const std::size_t row_est =
        entry.timestamp_utc.size() + entry.event.size() + entry.detail.size() +
        entry.prev_hash.size() + entry.hash.size() + 32;
    if (row_est > max_bytes - estimated_bytes) {
      estimated_bytes = max_bytes;
      break;
    }
    estimated_bytes += row_est;
  }

  std::string serialized;
  serialized.reserve(estimated_bytes);
  for (const auto& entry : entries_) {
    if (!HasValidEntryFields(entry)) {
      return false;
    }
    const std::string seq_str = FormatUint64Canonical(entry.seq);
    const std::size_t line_bytes =
        seq_str.size() + entry.timestamp_utc.size() + entry.event.size() +
        entry.detail.size() + entry.prev_hash.size() + entry.hash.size() + 6;
    if (line_bytes > kMaxLogLineBytes + 1 ||
        line_bytes > max_bytes - serialized.size()) {
      return false;
    }

    serialized.append(seq_str);
    serialized.push_back('\t');
    serialized.append(entry.timestamp_utc);
    serialized.push_back('\t');
    serialized.append(entry.event);
    serialized.push_back('\t');
    serialized.append(entry.detail);
    serialized.push_back('\t');
    serialized.append(entry.prev_hash);
    serialized.push_back('\t');
    serialized.append(entry.hash);
    serialized.push_back('\n');
  }
#if defined(_WIN32)
  return AtomicWriteFile(log_file_, serialized);
#else
  return AtomicWriteFile(log_file_, data_dir_, serialized);
#endif
}

AuditEntry AuditLedger::Append(const std::string& event,
                               const std::string& detail) {
  std::lock_guard<std::mutex> lock(mu_);
  if (load_corrupted_ || chain_broken_ ||
      entries_.size() >= kMaxLedgerEntries) {
    return AuditEntry{};
  }
  if (!entries_.empty() &&
      entries_.back().seq == std::numeric_limits<uint64_t>::max()) {
    return AuditEntry{};
  }

  AuditEntry entry{};
  entry.seq = entries_.empty() ? 1 : (entries_.back().seq + 1);
  entry.timestamp_utc = SanitizeField(NowIsoUtc());
  entry.event = SanitizeField(event);
  entry.detail = SanitizeField(detail);
  entry.prev_hash = entries_.empty() ? std::string(kGenesisHash)
                                     : entries_.back().hash;
  entry.hash = ComputeEntryHash(entry.seq, entry.timestamp_utc, entry.event,
                                entry.detail, entry.prev_hash);
  if (!HasValidEntryFields(entry)) {
    return AuditEntry{};
  }

  entries_.push_back(entry);
  ScopedEntryRollback rollback(entries_);
  if (!PersistLocked()) {
    return AuditEntry{};
  }
  rollback.Commit();
  return entry;
}

bool AuditLedger::VerifyChain() const {
  std::lock_guard<std::mutex> lock(mu_);
  if (load_corrupted_ || chain_broken_ || data_dir_.empty() ||
      log_file_.empty() || HasEmbeddedNul(data_dir_) ||
      HasEmbeddedNul(log_file_) || entries_.size() > kMaxLedgerEntries) {
    return false;
  }

#if defined(_WIN32)
  std::vector<AuditEntry> disk_entries;
  bool exists = false;
  if (!LoadLedgerFileWin32(log_file_, disk_entries, exists)) {
    return false;
  }
  if (!exists) {
    return entries_.empty();
  }
#else
  ScopedFd dir_fd;
  if (!OpenPinnedDirectory(data_dir_, dir_fd)) {
    return false;
  }

  ScopedFd file_fd;
  bool not_found = false;
  if (!OpenLogFilePinned(dir_fd.get(), log_file_.filename().string(), file_fd,
                         not_found)) {
    return false;
  }
  if (not_found) {
    return entries_.empty();
  }

  std::vector<AuditEntry> disk_entries;
  if (!ParseLogFileFromFd(file_fd.get(), disk_entries)) {
    return false;
  }
#endif
  if (disk_entries.size() != entries_.size()) {
    return false;
  }
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (!EntriesEqual(disk_entries[i], entries_[i])) {
      return false;
    }
  }
  return VerifyEntriesChain(disk_entries);
}

std::vector<AuditEntry> AuditLedger::Tail(std::size_t max_entries) const {
  std::lock_guard<std::mutex> lock(mu_);
  if (max_entries == 0 || entries_.empty()) {
    return {};
  }
  const std::size_t clamped_max = std::min(max_entries, kMaxTailEntries);
  if (entries_.size() <= clamped_max) {
    return entries_;
  }
  const std::size_t skip = entries_.size() - clamped_max;
  if (skip > static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max())) {
    return {};
  }
  const auto start_it =
      entries_.begin() + static_cast<std::ptrdiff_t>(skip);
  return std::vector<AuditEntry>(start_it, entries_.end());
}

std::vector<AuditEntry> AuditLedger::TailPage(std::size_t offset,
                                              std::size_t limit) const {
  std::lock_guard<std::mutex> lock(mu_);
  if (limit == 0 || entries_.empty() || offset >= entries_.size()) {
    return {};
  }
  const std::size_t clamped_limit = std::min(limit, kMaxTailEntries);
  const std::size_t end_index = entries_.size() - offset;
  const std::size_t count = std::min(clamped_limit, end_index);
  const std::size_t start_index = end_index - count;
  const std::size_t max_diff =
      static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max());
  if (start_index > max_diff || end_index > max_diff) {
    return {};
  }
  return std::vector<AuditEntry>(
      entries_.begin() + static_cast<std::ptrdiff_t>(start_index),
      entries_.begin() + static_cast<std::ptrdiff_t>(end_index));
}

}  // namespace prismd

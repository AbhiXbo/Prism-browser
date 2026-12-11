// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile QPACK & TLS Ticket Partition Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct QpackTicketPartition {
  bool qpack_table_partitioned = true;
  bool tls_ticket_fpi_isolated = true;
  bool webtransport_mtu_clamped = true;
  std::size_t total_profiles = 0;
  std::size_t isolated_profiles = 0;
  double isolation_pct = 100.0;
};

QpackTicketPartition BuildQpackTicketPartition(const ProfileStore& store);

std::string QpackTicketPartitionToJson(const QpackTicketPartition& report);

}  // namespace prismd

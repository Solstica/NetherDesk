// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "runtime/trusted_devices.h"
#include "SimpleIni.h"
#include <filesystem>
#include <stdexcept>

namespace netherdesk {
namespace fs = std::filesystem;

inline bool Present(const fs::path& path) {
  std::error_code ec;
  const auto st = fs::symlink_status(path, ec);
  if (ec && ec != std::errc::no_such_file_or_directory)
    throw std::runtime_error("Cannot securely inspect the selected profile");
  return st.type() != fs::file_type::not_found;
}
inline void RequireDirectory(const fs::path& p) {
  if (!fs::is_directory(fs::symlink_status(p)) || fs::is_symlink(fs::symlink_status(p)))
    throw std::runtime_error("Selected portable profile directory is absent or linked");
}
inline void RestoreEmptyFirstRun(const fs::path& portable_root) {
  const auto data = portable_root / "data";
  const auto trust = data / "trusted-devices";
  RequireDirectory(portable_root);
  RequireDirectory(data);
  RequireDirectory(trust); // v1's failed initialization already created it
  const auto config = data / "config.ini";
  if (!fs::is_regular_file(fs::symlink_status(config)))
    throw std::runtime_error("No regular local config.ini");
  CSimpleIniA ini;
  ini.SetUnicode();
  if (ini.LoadFile(config.c_str()) < 0 ||
      !ini.GetBoolValue("Settings","trusted_devices_only",false) ||
      !ini.GetBoolValue("Settings","ip_direct_only",false) ||
      !ini.GetBoolValue("Settings","enable_ip_direct",false))
    throw std::runtime_error("Not a restricted IP-only initial profile; stop");
  // Refuse any pre-existing trust material, including old cache copy. This
  // helper creates a new empty deny-all list only; it never repairs/rewrites an
  // established identity or admits any controller.
  if (Present(data/"identity.json") || Present(trust/"identity.json") || Present(trust/"devices.json") ||
      !fs::is_empty(trust))
    throw std::runtime_error("Trust or identity data already exists; no changes made");
  auto initial = std::make_unique<crossdesk::TrustedDevices>(trust, data, false);
  if (!initial->List().empty())
    throw std::runtime_error("Unexpected nonempty trust store");
  const auto identity = initial->PublicKey();
  initial.reset();
  // Read again with the exact existing-store requirement used by v1.
  crossdesk::TrustedDevices reopened(trust, data, true);
  if (reopened.PublicKey()!=identity || !reopened.List().empty())
    throw std::runtime_error("Created store failed restricted reload");
}
}

// Run against the actual ConfigCenter loader. The runner passes a new temp dir.
#include "config_center.h"
#include <cassert>
#include <filesystem>
#include <fstream>
using crossdesk::ConfigCenter;
int main(int argc, char** argv) {
  assert(argc == 2);
  std::filesystem::path dir(argv[1]);
  auto check_private = [](const ConfigCenter& config) {
    assert(config.IsIpDirectOnly() && config.IsIpDirectEnabled());
    assert(config.GetConnectionMode() == ConfigCenter::CONNECTION_MODE::DIRECT_IP);
    assert(config.IsTrustedDevicesOnly() && !config.IsClipboardSyncEnabled());
    assert(!config.IsSaveRemotePreviews() && !config.AutoDownloadUpdates() && !config.AutoInstallUpdates());
  };
  auto ini = dir / "config.ini";
  check_private(ConfigCenter(ini, ConfigCenter::LoadMode::ReadOnly));
  assert(!std::filesystem::exists(ini));
  check_private(ConfigCenter(ini));
  assert(std::filesystem::is_regular_file(ini));
  check_private(ConfigCenter(ini)); // reload after serialization
  std::ofstream(ini) << "[Settings]\nip_direct_only=false\nenable_ip_direct=false\n"
                         "trusted_devices_only=false\nclipboard_sync_enabled=true\n"
                         "save_remote_previews=true\nauto_download_updates=true\n";
  ConfigCenter existing(ini);
  assert(!existing.IsIpDirectOnly() && !existing.IsIpDirectEnabled());
  assert(!existing.IsTrustedDevicesOnly() && existing.IsClipboardSyncEnabled());
  assert(existing.IsSaveRemotePreviews() && existing.AutoDownloadUpdates());
}

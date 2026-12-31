// SPDX-License-Identifier: GPL-3.0-only
// Benign synthetic files only: no service install, capture, input or remote session.
#include "netherdesk_service_security.h"
#include <cassert>
#include <iostream>
using namespace crossdesk::service_security;
namespace {
struct Descriptor {
  PSECURITY_DESCRIPTOR p = nullptr;
  SECURITY_ATTRIBUTES a{sizeof(SECURITY_ATTRIBUTES), nullptr, FALSE};
  explicit Descriptor(const wchar_t* sddl) {
    assert(ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl, SDDL_REVISION_1, &p, nullptr));
    a.lpSecurityDescriptor = p;
  }
  ~Descriptor() { if (p) LocalFree(p); }
};
void File(const fs::path& path, SECURITY_ATTRIBUTES* a) {
  Handle h(CreateFileW(path.c_str(), GENERIC_WRITE, 0, a, CREATE_NEW,
                       FILE_ATTRIBUTE_NORMAL, nullptr));
  assert(h.value != INVALID_HANDLE_VALUE);
  DWORD n=0;
  const char data[]="SYNTHETIC FIXTURE, NOT AN EXECUTABLE";
  assert(WriteFile(h.value,data,sizeof(data),&n,nullptr) && n==sizeof(data));
}
}
int main() {
  assert(LocalProcessPrivileged());
  // Test fixture ACLs are restricted at object creation. Never modify the ACL
  // of Program Files, an existing installation or any user's files.
  const auto nonce = PrivateFrameName(L"Fixture");
  assert(ValidPrivateFrameName(nonce,L"Fixture"));
  assert(!ValidPrivateFrameName(nonce,L"Mapping"));
  assert(nonce != PrivateFrameName(L"Fixture"));
  wchar_t program_files[32768]{};
  DWORD n=GetEnvironmentVariableW(L"ProgramFiles",program_files,32768);
  assert(n && n<32768);
  const auto root = fs::path(program_files) /
      (L"NetherDesk-security-fixture-" + nonce.substr(nonce.size()-38));
  Descriptor protected_acl(L"O:BAD:P(A;OICI;GA;;;SY)(A;OICI;GA;;;BA)(A;OICI;GRGX;;;BU)");
  Descriptor file_acl(L"O:BAD:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGX;;;BU)");
  Descriptor writable_acl(L"O:BAD:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGW;;;AU)");
  assert(CreateDirectoryW(root.c_str(), &protected_acl.a));
  struct Cleanup { fs::path root; ~Cleanup(){std::error_code ec;fs::remove_all(root,ec);}} cleanup{root};
  for (const auto* name : {L"CrossDesk.exe",L"crossdesk_service.exe",L"crossdesk_session_helper.exe"})
    File(root/name,&file_acl.a);
  assert(ProtectedPath(root,PathCheck::directory));
  assert(ProtectedPath(root/L"CrossDesk.exe",PathCheck::file));
  assert(ProtectedInstallation(root/L"crossdesk_service.exe"));
  File(root/L"writable.dll",&writable_acl.a);
  assert(!ProtectedPath(root/L"writable.dll",PathCheck::file));
  assert(!ProtectedInstallation(root/L"crossdesk_service.exe"));
  assert(fs::remove(root/L"writable.dll"));
  assert(CreateHardLinkW((root/L"linked.dll").c_str(),(root/L"CrossDesk.exe").c_str(),nullptr));
  assert(!ProtectedPath(root/L"CrossDesk.exe",PathCheck::file));
  assert(!ProtectedInstallation(root/L"crossdesk_service.exe"));
  assert(fs::remove(root/L"linked.dll"));
  assert(ProtectedInstallation(root/L"crossdesk_service.exe"));
  const auto temp = fs::temp_directory_path();
  assert(!ProtectedInstallation(temp/L"crossdesk_service.exe"));
  assert(!LocalInstallationProtected());  // fixture process != installed product
  std::cout << "Windows synthetic ACL/owner, hardlink, protected deployment and private object name checks passed\n";
}

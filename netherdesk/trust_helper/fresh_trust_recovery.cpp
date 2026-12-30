// SPDX-License-Identifier: GPL-3.0-only
#include "fresh_trust_recovery.h"
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#include <tlhelp32.h>
#include <cwchar>

namespace {
bool CrossDeskStopped() {
  HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
  if (snapshot==INVALID_HANDLE_VALUE) return false;
  PROCESSENTRY32W p{};p.dwSize=sizeof(p);
  bool clear=Process32FirstW(snapshot,&p)!=FALSE;
  if(clear) do {
    if (_wcsicmp(p.szExeFile,L"CrossDesk.exe")==0 || _wcsicmp(p.szExeFile,L"crossdesk_service.exe")==0 || _wcsicmp(p.szExeFile,L"crossdesk_session_helper.exe")==0) {clear=false;break;}
  } while(Process32NextW(snapshot,&p));
  CloseHandle(snapshot);return clear;
}
bool PlainPath(const std::filesystem::path& p) {
  DWORD v=GetFileAttributesW(p.c_str());
  return v!=INVALID_FILE_ATTRIBUTES && (v&FILE_ATTRIBUTE_REPARSE_POINT)==0;
}
}
int wmain(int argc,wchar_t** argv) {
  try {
    if(argc!=3 || std::wcscmp(argv[1],L"--initialize-empty-trust")!=0)
      throw std::runtime_error("Usage: NetherDesk-FirstRun-Repair.exe --initialize-empty-trust <portable directory>");
    if(!CrossDeskStopped()) throw std::runtime_error("Close CrossDesk completely before recovery");
    std::filesystem::path root(argv[2]);
    if(!root.is_absolute() || !PlainPath(root) || !PlainPath(root/"data") ||
       !PlainPath(root/"data"/"trusted-devices") || !PlainPath(root/"data"/"config.ini") ||
       !PlainPath(root/"CrossDesk.exe") || !std::filesystem::is_regular_file(root/"CrossDesk.exe"))
       throw std::runtime_error("Select the actual unpacked portable CrossDesk directory, without linked paths");
    netherdesk::RestoreEmptyFirstRun(root);
    std::cout<<"SUCCESS: created and reloaded an empty trusted-device list; no controller was authorized.\n";
    return 0;
  } catch(const std::exception& e) {
    std::cerr<<"STOP: "<<e.what()<<"\nExisting keys and trust list must not be deleted.\n";return 1;
  }
}
#else
int main(int argc,char** argv) { (void)argc;(void)argv;std::cerr<<"Windows local repair helper only.\n";return 1; }
#endif

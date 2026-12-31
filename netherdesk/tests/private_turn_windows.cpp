#include "netherdesk_private_turn_windows.h"
#include <objbase.h>
#include <cassert>
#include <iostream>
using namespace crossdesk::private_turn;
int main() {
  // Only synthetic credentials in the runner's own session, unique target.
  GUID id{};
  assert(SUCCEEDED(CoCreateGuid(&id)));
  wchar_t guid[40]{};
  assert(StringFromGUID2(id,guid,40)>0);
  std::wstring safe(guid);
  safe.erase(safe.begin()); safe.pop_back();
  const std::wstring url=L"turn:fixture-"+safe+L".invalid:3478?transport=udp";
  const std::wstring target=std::wstring(kCredentialPrefix)+url;
  SetEnvironmentVariableW(kUrl,nullptr);
  SetEnvironmentVariableW(kExpiry,nullptr);
  { LoadResult fresh; assert(Load(fresh)==Status::Absent); }
  assert(SetEnvironmentVariableW(kUrl,url.c_str()));
  { LoadResult partial; assert(Load(partial)==Status::Invalid); }
  assert(SetEnvironmentVariableW(kExpiry,L"2000000000"));
  wchar_t user[]=L"fixture-user";
  wchar_t secret[]=L"fixture-temp-token";
  CREDENTIALW item{};
  item.Type=CRED_TYPE_GENERIC;
  item.TargetName=const_cast<wchar_t*>(target.c_str());
  item.UserName=user;
  item.CredentialBlobSize=sizeof(secret);
  item.CredentialBlob=reinterpret_cast<BYTE*>(secret);
  item.Persist=CRED_PERSIST_SESSION;
  PCREDENTIALW old=nullptr;
  assert(!CredReadW(target.c_str(),CRED_TYPE_GENERIC,0,&old) && GetLastError()==ERROR_NOT_FOUND);
  if(!CredWriteW(&item,0)) {
    std::cerr<<"Fixture CredWriteW unavailable, Win32 error "<<GetLastError()<<"\n";
    return 1;
  }
  // Never make the experiment interactive through a test bypass. This
  // separately exercises the exact credential reader used by production.
  struct Cleanup {
    const std::wstring& name;
    ~Cleanup() {
      CredDeleteW(name.c_str(),CRED_TYPE_GENERIC,0);
      SetEnvironmentVariableW(kUrl,nullptr);
      SetEnvironmentVariableW(kExpiry,nullptr);
    }
  } cleanup{target};
  LoadResult result;
  result.url.assign(url.begin(),url.end());
  assert(detail::ReadCurrentUserCredential(result));
  assert(result.username=="fixture-user" && result.password=="fixture-temp-token");
  const auto view=result.View();
  assert(view.url_size==result.url.size() && view.password_size==result.password.size());
  LoadResult gated;
  assert(Load(gated)==(InteractiveUser()?Status::Ready:Status::Invalid));
  assert(CredDeleteW(target.c_str(),CRED_TYPE_GENERIC,0));
  LoadResult missing;
  assert(Load(missing)==Status::Invalid);
  std::cout<<"PASS Windows synthetic current-user credential read, interactive gate and missing entry refusal\n";
}

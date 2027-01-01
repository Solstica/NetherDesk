// Independent native equivalent of the upstream private-file ACL predicate.
// Metadata-only, no reading/logging file contents.
#include <windows.h>
#include <aclapi.h>
#include <vector>
#include <iostream>
#include <cwchar>
int wmain(int argc,wchar_t** argv) {
  if(argc!=4)return 2;
  const bool dir=std::wcscmp(argv[2],L"directory")==0;
  const bool expected=std::wcscmp(argv[3],L"accept")==0;
  bool ok=false;
  HANDLE f=CreateFileW(argv[1],dir?READ_CONTROL:GENERIC_READ|READ_CONTROL,
      FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr);
  if(f!=INVALID_HANDLE_VALUE){
    BY_HANDLE_FILE_INFORMATION info{};
    HANDLE token=nullptr;
    if(GetFileInformationByHandle(f,&info)&&
       !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
       (((info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0)==dir)&&
       (dir||info.nNumberOfLinks==1)&&
       OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)){
      DWORD n=0;GetTokenInformation(token,TokenUser,nullptr,0,&n);
      std::vector<BYTE> bytes(n);
      if(n&&GetTokenInformation(token,TokenUser,bytes.data(),n,&n)){
        PSID owner=nullptr;PACL acl=nullptr;PSECURITY_DESCRIPTOR sd=nullptr;
        auto user=reinterpret_cast<TOKEN_USER*>(bytes.data())->User.Sid;
        if(GetSecurityInfo(f,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
            &owner,nullptr,&acl,nullptr,&sd)==ERROR_SUCCESS){
          ok=owner&&EqualSid(owner,user)&&acl&&acl->AceCount>0;
          for(DWORD i=0;ok&&i<acl->AceCount;++i){
            void* raw=nullptr;
            if(!GetAce(acl,i,&raw)){ok=false;break;}
            auto ace=static_cast<ACCESS_ALLOWED_ACE*>(raw);
            ok=ace->Header.AceType==ACCESS_ALLOWED_ACE_TYPE&&EqualSid(&ace->SidStart,user);
          }
        }
        if(sd)LocalFree(sd);
      }
      CloseHandle(token);
    }
    CloseHandle(f);
  }
  std::cout<<(ok?"private-accepted":"private-rejected")<<std::endl;
  return ok==expected?0:1;
}

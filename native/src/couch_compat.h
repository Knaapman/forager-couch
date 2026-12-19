#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <cwchar>
#pragma comment(lib, "bcrypt.lib")
namespace coop::compat {
// The installer also checks these files. Steam may change them between launches.
// Only run on the installer thread, never inside DllMain.
inline bool Matches(const wchar_t* name, unsigned length, const char* expected) {
    HANDLE file=CreateFileW(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                            OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if(file==INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    BCRYPT_ALG_HANDLE alg=nullptr;
    BCRYPT_HASH_HANDLE hash=nullptr;
    bool ok=GetFileSizeEx(file,&size) && size.QuadPart==length &&
        BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0 &&
        BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)>=0;
    unsigned char buf[32768], result[32]{};
    DWORD left=length;
    while(ok && left) {
        DWORD got=0;
        ok=ReadFile(file,buf,left<sizeof(buf)?left:DWORD(sizeof(buf)),&got,nullptr) &&
           got && BCryptHashData(hash,buf,got,0)>=0;
        if(ok) left-=got;
    }
    if(ok) ok=BCryptFinishHash(hash,result,sizeof(result),0)>=0;
    if(hash) BCryptDestroyHash(hash);
    if(alg) BCryptCloseAlgorithmProvider(alg,0);
    CloseHandle(file);
    constexpr char digits[]="0123456789ABCDEF";
    for(unsigned i=0;ok && i<32;i++)
        ok=digits[result[i]>>4]==expected[i*2] && digits[result[i]&15]==expected[i*2+1];
    return ok;
}
inline bool OriginalFiles() {
    wchar_t file[4096]{};
    const DWORD n=GetModuleFileNameW(nullptr,file,4096);
    if(!n || n>=4096 || !Matches(file,25558016,"AD2B90F164320F646C340B0BE60AF966851DFDC74DCE366580F3DCD531853AE6")) return false;
    wchar_t* leaf=wcsrchr(file,L'\\');
    if(!leaf || wcscpy_s(leaf+1,4096-(leaf+1-file),L"data.win")) return false;
    return Matches(file,107006660,"0F5CCBFBBD80DD7EB5F1C4FDE676C4C1F8F1DC77E24BCCE9086D8EC2B38144E8");
}
}

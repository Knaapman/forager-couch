#pragma once
#include <windows.h>
#include <string>
#include <sstream>
#include <algorithm>
#include <vector>

// The game talks only to its own bundled child over inherited handles. The
// loopback /host page and LAN endpoints are owned by that child. No hidden
// service, machine-wide installation or listener at game startup.
namespace coop::phones {
inline bool Bits(const std::string& value) {
    return value.size()==33*33 && value.find_first_not_of("01")==std::string::npos;
}
struct Display {
    std::string address,seats="0000",permissions="0000",code,pair,apk,error;
    unsigned invitation=0,port=0,revision=0,installs=0;
    ULONGLONG until=0,received=0;
    // STATUS and PERMS can straddle two pipe reads. Publish the entire
    // update together so a new device never inherits the prior grant on TV.
    struct Status {
        std::string seats,code,pair;
        unsigned invitation=0;
        ULONGLONG until=0;
    } staged;
    bool Update(const std::string& line) {
        std::istringstream input(line);
        std::string tag,extra;
        input>>tag;
        if(tag=="READY") {
            std::string url; int a,b,c,d,p; char junk[2]{};
            if(!(input>>url) || (input>>extra) || url.size()>32 ||
               sscanf_s(url.c_str(),"http://%3d.%3d.%3d.%3d:%5d%1s",&a,&b,&c,&d,&p,junk,2u)!=5 ||
               a<1||a>254||b<0||b>255||c<0||c>255||d<0||d>255||p<1||p>65535) return false;
            address=url.substr(7);port=unsigned(p);error.clear();return true;
        }
        if(tag=="ERROR") {
            std::string why;std::getline(input,why);
            error=why.find("Another live host")!=std::string::npos?"close old host   wait five seconds":
                  why.find("port already in use")!=std::string::npos?"port in use   close old host":"check wi-fi and restart";
            return true;
        }
        if(tag=="INSTALL") {
            std::string qr;
            if(!(input>>qr) || (input>>extra) || (qr!="-"&&!Bits(qr))) return false;
            apk=qr;++installs;return true;
        }
        if(tag=="PERMS") {
            std::string grants;
            if(staged.seats.empty() || !(input>>grants) || (input>>extra) || grants.size()!=4 ||
               grants.find_first_not_of("01")!=std::string::npos) {staged={};return false;}
            permissions=grants;
            seats=staged.seats;code=staged.code;pair=staged.pair;
            invitation=staged.invitation;until=staged.until;
            staged={};received=GetTickCount64();++revision;
            return true;
        }
        if(tag!="STATUS") return false;
        staged={};
        int seat,seconds;std::string states,pin,qr;
        if(!(input>>states>>seat>>pin>>seconds>>qr) || (input>>extra) || seat<0 || seat>4 ||
           seconds<0 || seconds>120 || states.size()!=4 || states.find_first_not_of("012")!=std::string::npos ||
           pin.size()!=6 || pin.find_first_not_of("0123456789")!=std::string::npos ||
           (seat?(!Bits(qr) || states[seat-1]!='0'):qr!="-")) return false;
        staged={states,pin,seat?qr:"",unsigned(seat),GetTickCount64()+1000ull*seconds};
        return true;
    }
};
class Host {
    HANDLE child=nullptr,reader=nullptr,writer=nullptr;
    ULONGLONG started=0,polled=0;
    std::string partial;
    static void Release(HANDLE& h) {if(h && h!=INVALID_HANDLE_VALUE) CloseHandle(h);h=nullptr;}
    void Reset() {
        Release(reader);Release(writer);Release(child);
        started=polled=0;partial.clear();
        auto error=display.error;
        display={};display.error=error;
    }
public:
    Display display;
    Host()=default;
    Host(const Host&)=delete;
    Host& operator=(const Host&)=delete;
    ~Host() {Release(writer);Release(reader);Release(child);}
    bool Active() const {return child!=nullptr;}
    bool Ready() const {return child && writer && display.port && display.received;}
    bool Stopping() const {return child && !writer;}
    void Stop() {
        // EOF asks Node to release the sessions, heartbeat and sockets. Never
        // signal or terminate an unrelated process, including a previous host.
        Release(writer);display.pair.clear();display.invitation=0;display.apk.clear();
        display.staged={};display.code.clear();
    }
    void Poll() {
        if(!child) return;
        const auto now=GetTickCount64();
        if(now<polled+65) return;
        polled=now;
        if(reader) for(int n=0;n<8;++n) {
            DWORD available=0,size=0;char buf[2048];
            if(!PeekNamedPipe(reader,nullptr,0,nullptr,&available,nullptr)||!available) break;
            if(!ReadFile(reader,buf,(std::min)(available,DWORD(sizeof(buf))),&size,nullptr) || !size) break;
            partial.append(buf,size);
            for(;;) {
                const auto end=partial.find('\n');
                if(end==std::string::npos) break;
                if(writer) display.Update(partial.substr(0,end));
                partial.erase(0,end+1);
            }
            if(partial.size()>4096) partial.clear();
        }
        if(WaitForSingleObject(child,0)==WAIT_OBJECT_0) {
            if(writer && display.error.empty()) display.error="connection lost   check wi-fi";
            Reset();
        } else if(writer && (!display.received?now>started+12000:now>display.received+6000)) {
            display.error="timed out   check wi-fi";Stop();
        }
    }
    bool Send(const std::string& line) {
        // The TV menu waits for each reply. A fixed cooldown used to drop
        // a second tap even after the first command had been acknowledged.
        if(!Ready() || GetTickCount64()>display.received+3500 || line.empty() ||
           line.size()>18 || line.find_first_of("\r\n")!=std::string::npos) return false;
        DWORD count=0;const auto packet=line+"\n";
        return WriteFile(writer,packet.data(),DWORD(packet.size()),&count,nullptr) && count==packet.size();
    }
    bool Start(const std::wstring& directory,unsigned loopbackPort=0) {
        if(child) return false;
        display={};display.error="reinstall forager couch";
        const std::wstring exe=directory+L"\\runtime\\node.exe";
        const std::wstring bind=loopbackPort?L"--port "+std::to_wstring(loopbackPort):L"--lan";
        auto command=L"\""+exe+L"\" server/start.mjs --live "+bind+L" --parent "+
                     std::to_wstring(GetCurrentProcessId());
        if(GetFileAttributesW(exe.c_str())==INVALID_FILE_ATTRIBUTES ||
           GetFileAttributesW((directory+L"\\server\\start.mjs").c_str())==INVALID_FILE_ATTRIBUTES) return false;
        HANDLE input=nullptr,output=nullptr;
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        bool valid=CreatePipe(&input,&writer,&sa,4096) && CreatePipe(&reader,&output,&sa,32768) &&
            SetHandleInformation(writer,HANDLE_FLAG_INHERIT,0) && SetHandleInformation(reader,HANDLE_FLAG_INHERIT,0);
        // Limit handle inheritance to the two child ends, including in Steam.
        STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
        si.StartupInfo.hStdInput=input;si.StartupInfo.hStdOutput=output;si.StartupInfo.hStdError=output;
        SIZE_T bytes=0;
        InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
        std::vector<unsigned char> list(bytes);
        si.lpAttributeList=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(list.data());
        HANDLE inherited[]={input,output};
        PROCESS_INFORMATION pi{};
        if(valid && InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes)) {
            if(UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,inherited,sizeof(inherited),nullptr,nullptr) &&
               CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,TRUE,
                   CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,nullptr,directory.c_str(),&si.StartupInfo,&pi)) {
                CloseHandle(pi.hThread);child=pi.hProcess;
                display.error.clear();started=GetTickCount64();
            }
            DeleteProcThreadAttributeList(si.lpAttributeList);
        }
        Release(input);Release(output);
        if(!child) Reset();
        return Active();
    }
};
} // namespace coop::phones

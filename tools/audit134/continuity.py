"""Run offline continuity checks for issues found in 1.3.4-dev. No Steam or game access."""
import ctypes
import os
from pathlib import Path
import tempfile
import subprocess
here=Path(__file__).resolve().parent
repo=here.parents[1]
kernel=ctypes.WinDLL("kernel32")
assert kernel.SetPriorityClass(ctypes.c_void_p(-1),0x40) # IDLE_PRIORITY_CLASS
def run(suite,cut,extra):
    fixture=repo/"tools"/"gametest"/("couch_"+suite+"_test")
    cpp=(fixture/"test.cpp").read_text(encoding="utf-8-sig")
    assert cpp.count(cut)==1
    cpp=cpp.split(cut)[0]+extra
    cmd=(fixture/"run.cmd").read_text(encoding="utf-8-sig")
    cmd=cmd.split("cl /nologo /W3" if suite=="actor" else "for %%f in (test.exe")[0]
    cmd+="popd\nexit /b 0\n:failure\n:missing\nexit /b 1\n"
    with tempfile.TemporaryDirectory(dir=here) as work:
        tmp=Path(work)
        (tmp/"test.cpp").write_text(cpp,encoding="utf8")
        (tmp/"probe.cmd").write_text(cmd,encoding="ascii")
        env=dict(os.environ,TMP=work,TEMP=work,LOCALAPPDATA=work)
        result=subprocess.run([str(tmp/"probe.cmd")],env=env,cwd=tmp,capture_output=True,text=True)
        print(result.stdout,end="")
        if result.stderr: print(result.stderr)
        result.check_returncode()
run("actor","    step();CHECK(!Active());",r"""
    auto clear=[&](){
        Reset();live=false;room=yyc::kRoomGame;one={1,660,640,3};p={};slot=3;
        settings=false;discovery=false;coverKind=rewardSeen=rewardId=0;bag=hostBag=menu=false;
        home::Config()={};
    };
    for(int k=1;k<=4;k++){
        clear();
        if(k==1)discovery=true;
        if(k==2)rewardId=100900;
        if(k==3)coverKind=287;
        if(k==4)menu=true;
        step(); // guest already connected before pressing Start
        p.tool=126;ammo=3;step(1,start|rt,1);
        CHECK(!Active() && !live && !rewardSeen && ammo==3 && !g.frames);
        std::printf("C01 start during %s => joined=%d frame=%d x=%.1f rewardSeen=%d ammo=%d/3\n",k==1?"discovery":k==2?"reward":k==3?"native 287":"menu control",Active(),g.frames,two.x,rewardSeen,ammo);
    }
    clear();step(1,start);p.hp=0;step();step(600);
    CHECK(P2Down() && g.rescue.remaining==2*kSecond);
    std::printf("C02 P2 down before replacement, remaining %.2f sec\n",g.rescue.remaining/double(kSecond));
    one.id=11;room=14;step(2);
    CHECK(P2Down() && g.rescue.player==11 && g.rescue.remaining==2*kSecond-kSecond/60);
    std::printf("C02 P2 down after room change with replacement, down=%d remaining %.2f sec\n",P2Down(),g.rescue.remaining/double(kSecond));
    clear();step(1,start);p.hp=0;step();step(600);
    room=14;step(2);
    CHECK(P2Down() && g.rescue.remaining==2*kSecond-kSecond/60);
    std::printf("C02 control, same host, down=%d remaining %.2f sec\n",P2Down(),g.rescue.remaining/double(kSecond));
    clear();step(1,start);one.hp=0;step();step(600);
    one.id=11;room=14;step(2);
    CHECK(!P1Down() && one.hp==1 && !NativeDeathActive());
    std::printf("C02 P1 down after replacement host with 1 hp => down=%d hp=%.1f\n",P1Down(),one.hp);
    clear();step(1,start);p.energy=0;step(290);p.hp=3;g.iced=60;
    CHECK(g.exhaust==290 && g.iced==60);
    std::printf("C03 prior to P2 disconnect, exhaust=%d ice=%d\n",g.exhaust,g.iced);
    step(1,0,0,0,false);step(1,start);step(20);
    CHECK(g.exhaust==0 && g.iced>=38 && g.iced<=40 && p.hp==2);
    std::printf("C03 after immediate rejoin +20, exhaust=%d ice=%d hp=%.1f\n",g.exhaust,g.iced,p.hp);
    clear();step(1,start);p.energy=0;step(290);p.hp=3;g.iced=60;step(22);
    CHECK(g.exhaust==0 && g.iced==38 && p.hp==2);
    std::printf("C03 without disconnect, exhaust=%d ice=%d hp=%.1f\n",g.exhaust,g.iced,p.hp);
    clear();step(1,start);p.hp=0;step();step(600);room=9;step();room=yyc::kRoomGame;step(16);
    CHECK(P2Down() && g.rescue.remaining==2*kSecond-15*kSecond/60);
    std::printf("C04 after skill-avatar steps during P2 down, down=%d remaining %.2f sec\n",P2Down(),g.rescue.remaining/double(kSecond));
    clear();step(1,start);one.hp=0;step();step(600);room=9;step();room=yyc::kRoomGame;step(16);
    CHECK(P1Down() && g.rescue.remaining==2*kSecond-15*kSecond/60);
    std::printf("C04 after skill-avatar steps during P1 down, down=%d hp=%.1f\n",P1Down(),one.hp);
    clear();step(1,start);discovery=true;step(5,rt,1);
    CHECK(g.frames==1 && two.x==676);
    std::printf("C01 already joined + discovery control => frame=%d x=%.1f\n",g.frames,two.x);

    clear();step(1,start);one.hp=0;step();step(600);
    slot=-1;step();slot=3;step();step(1,start);
    CHECK(Active() && P1Down() && g.rescue.remaining<=2*kSecond);
    std::printf("C06 one missing slot sample with P1 down => joined=%d P1 down=%d hp=%.1f\n",Active(),P1Down(),one.hp);
    clear();step(1,start);p.hp=0;step();step(600);
    slot=-1;step();slot=3;step();step(1,start);
    CHECK(Active() && P2Down() && !p.hp && g.rescue.remaining<=2*kSecond);
    std::printf("C06 one missing slot sample with P2 down => joined=%d P2 down=%d hp=%.1f\n",Active(),P2Down(),p.hp);
    clear();step(1,start);p.hp=0;step();step(600);room=14;one.id=11;
    step(2,0,0,0,false);step(1,start);
    CHECK(Active() && P2Down() && !p.hp && g.rescue.remaining<2*kSecond);
    std::printf("C02 P2 down, host replaced + missing P2 pad on arrival => joined=%d down=%d hp=%.1f\n",Active(),P2Down(),p.hp);
    clear();step(1,start);p.hp=0;step();step(600);room=14;
    step(2,0,0,0,false);step(1,start);
    CHECK(Active() && P2Down() && !p.hp && g.rescue.remaining<2*kSecond);
    std::printf("C02 control, same host + missing P2 pad on arrival => joined=%d down=%d hp=%.1f\n",Active(),P2Down(),p.hp);
    return 0;
}
#endif // legacy actor main
""")
run("save","    WIN32_FILE_ATTRIBUTE_DATA attrs{};",r"""
    account=111;put(marker,vdf(111));home::Config().backups=0;
    home::BeginFrame(nullptr);finishWith(partner(1));
    home::BeginFrame(nullptr);verify(partner(1));home::EndSession();
    account=0;home::BeginFrame(nullptr);
    account=111;home::BeforeJoin(); // repair before the next 2-second poll
    CHECK(home::account==111 && home::Data().items.at(1)==21);
    std::printf("C05 valid source at join %d, session owner %d, loaded stacks %u, warning=%s\n",
        int(home::Account()),int(home::account),unsigned(home::Data().items.size()),lastNotice.c_str());
    home::Data()=partner(2);home::Dirty();home::EndSession();
    CHECK(!fs::exists(profiles/"Recovery"));
    std::printf("C05 recovery copy exists=%d\n",fs::exists(profiles/"Recovery"));
    home::BeginFrame(nullptr);
    CHECK(home::Data().items.at(1)==42);
    std::printf("C05 reopened after interruption, item 1 count=%d (old 21, changed 42)\n",home::Data().items[1]);
    home::EndSession();
    const auto verifiedState=state(profiles);
    account=0;home::BeginFrame(nullptr);
    home::Data()=partner(1);home::Dirty();account=111;home::BeforeJoin();
    CHECK(!home::account && home::Data().items.at(1)==21);
    home::EndSession();CHECK(state(profiles)==verifiedState && !fs::exists(profiles/"Recovery"));
    put(marker,"partial");home::BeginFrame(nullptr);put(marker,vdf(111));home::next=0;
    home::BeginFrame(nullptr);home::BeforeJoin();
    CHECK(home::account==111 && home::Data().items.at(1)==42);
    std::printf("C05 repaired marker before join, verified=%d bound=%d stacks=%u\n",int(home::Account()),int(home::account),unsigned(home::Data().items.size()));
    home::EndSession();
}
int main(){run(fs::current_path()/"scratch");}
#endif
""")


def settings():
    fixture=repo/"tools/gametest/couch_bag_test"
    flow=(fixture/"flow.cpp").read_text(encoding="utf-8-sig").split("    Frame(B,B);Frame();")[0]+r"""
    auto key=[](unsigned button){Frame(0,button);Frame();};
    for(int k=0;k<2;k++){
        home::ResetPanel();Reset();home::Config()={};
        home::savedPace=home::Config().xpPace;
        Frame();key(XINPUT_GAMEPAD_BACK);CHECK(home::SettingsOpen());
        key(Down);key(Right);CHECK(home::Config().xpPace==0);
        key(XINPUT_GAMEPAD_RIGHT_SHOULDER);key(Down);key(Down);key(Right);
        CHECK(!home::Config().swap); // controller reassignment is staged until explicit close
        if(k==0)home::ResetPanel();else key(B);
        CHECK(!home::SettingsOpen() && home::savedPace==0 && home::Config().xpPace==0 && home::Config().swap==k);
        std::printf("C07 %s => open=%d live pace=%d persisted pace=%d\n",k?"close normally":"interrupt panel",home::SettingsOpen(),home::Config().xpPace,home::savedPace);
    }
    return 0;
}
#include "phone_fixture.h"
"""
    cmd=(fixture/"run.cmd").read_text(encoding="utf-8-sig")
    cmd=cmd.split("cl /nologo")[0]+cmd[cmd.index('set "SRC='):]
    with tempfile.TemporaryDirectory(dir=here) as work:
        tmp=Path(work)
        for name in ("test.cpp","menu.cpp"):
            (tmp/name).write_bytes((fixture/name).read_bytes())
        (tmp/"phone_fixture.h").write_bytes((fixture.parent/"phone_fixture.h").read_bytes())
        (tmp/"flow.cpp").write_text(flow,encoding="utf8")
        (tmp/"probe.cmd").write_text(cmd,encoding="ascii")
        env=dict(os.environ,TMP=work,TEMP=work,LOCALAPPDATA=work)
        result=subprocess.run([str(tmp/"probe.cmd")],env=env,cwd=tmp,capture_output=True,text=True)
        print(result.stdout,end="")
        if result.stderr: print(result.stderr)
        result.check_returncode()
settings()
print('PASS C01-C07 continuity controls')

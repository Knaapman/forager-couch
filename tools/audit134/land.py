"""Fault injection in the island seller and shared wallet. No Steam or Forager required."""
import pathlib, subprocess, tempfile
base=pathlib.Path(__file__).resolve().parent
repo=base.parents[1]
tests=repo/'tools/gametest/couch_view_test'
def replace(old,new):
    global code
    assert code.count(old)==1,old
    code=code.replace(old,new)
code=(tests/'test.cpp').read_text(encoding='utf-8-sig')
replace('bool failedSpawn=false,','int fault=0; bool failedSpawn=false,')
replace('if(id==1 && key==0x10c) *out=Real(islands.wallet);',"""if(id==1 && key==0x10c && islands.fault==1 && islands.debits==1) {
        islands.fault=0;return false;
    }
    if(id==1 && key==0x10c) *out=Real(islands.wallet);""")
replace('*r=Real(islands.owned[t]);',"""*r=Real(islands.owned[t]);
        if(islands.fault==2 && t==23 && islands.spawns){islands.fault=0;r->kind=kUndefined;}""")
replace('++islands.spawns;',"""++islands.spawns;
        if(islands.fault==3) islands.wallet+=5;""")
at='        puts("PASS both owners need visible land warnings through the penultimate step before payment");'
replace(at,at+"""
        for(int owner: {1,2}) for(int fault: {0,1,2,3,4,5,6}) {
            fresh();islands.fault=fault;
            islands.failedSpawn=(fault==3 || fault==4);
            for(int i=1;i<=60;++i){
                home::BeginDecisionFrame();
                couch_input::Pad p{};p.connected=true;p.down=accept;
                if(i==1)p.pressed=accept;
                if(i==45 && fault==6)p.rx=1.f;
                CHECK(!couch_land::Step(&one,p,owner));
                if(fault!=5 || i<57)couch_land::Draw(owner,false);
                auto& d=home::decisions[owner-1];if(d.held)d.shownAt=GetTickCount64();
            }
            printf("L%02d P%d wallet=%.0f owned=%d spawns=%d saves=%d writes=%d\\n",fault,owner,
                islands.wallet,int(islands.owned[23]),islands.spawns,islands.saves,islands.debits);
        }
        couch_land::Reset();islands=Islands{};
""")
cmd=(tests/'run.cmd').read_text(encoding='utf-8-sig')
with tempfile.TemporaryDirectory(dir=base) as work:
    tmp=pathlib.Path(work)
    (tmp/'test.cpp').write_text(code,encoding="utf-8")
    (tmp/'probe.cmd').write_text(cmd,encoding='ascii')
    p=subprocess.run([str(tmp/'probe.cmd')],cwd=tmp,capture_output=True,text=True,
                     creationflags=subprocess.IDLE_PRIORITY_CLASS|subprocess.CREATE_NO_WINDOW)
    report='\n'.join(line for line in (p.stdout+p.stderr).splitlines() if not line.startswith('PASS '))
    print(report)
    p.check_returncode()

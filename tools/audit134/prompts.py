"""Run P01-P13 checks with fake game objects, input reports and GUI draws."""
import pathlib, subprocess, tempfile
base=pathlib.Path(__file__).resolve().parent
src=base.parents[1]
tests=src/'tools/gametest/couch_bag_test'
def insert(s,needle,value):
    assert s.count(needle)==1,needle
    return s.replace(needle,value+'\n'+needle)
test=(tests/'test.cpp').read_text(encoding='utf-8-sig')
test=test.split('    // Let both controllers page, filter and transfer')[0]+(base/'observations.inc').read_text(encoding='utf-8-sig')+'}\n#endif\n'
# The upstream glyph check assumes single-target scenes. NPC and chicken share a scene here.
test=test.replace('sx==((fake::piece>=65 && fake::piece<=69) || fake::piece==71?1./6.:.14)','sx==1./6. || sx==.14')
test=insert(test,'    if(actor==&npc && key==va::YYVar_bbox_top)', '    if((actor==&furnace || actor==&chest) && key==va::YYVar_bbox_top) return -12;')
test=insert(test,'    if(id==888 && slot==0x8D0)', '    if((id==100 || id==777) && slot==0x8D0) return false;')
test="void DelayDoor(); void AgeTrip();\n"+test
with tempfile.TemporaryDirectory(prefix='probe-',dir=base) as temp:
    tmp=pathlib.Path(temp)
    for f in ('test.cpp','menu.cpp'):
        (tmp/f).write_text(test if f=='test.cpp' else (tests/f).read_text(encoding='utf-8-sig'),encoding='utf-8')
    with (tmp/'menu.cpp').open('a', encoding='utf-8') as f: f.write("\nvoid AgeTrip() { coop::couch_items::trip.offer.end=0; }\nvoid DelayDoor() { coop::couch_items::transitionDelay=75; }\n")
    flow=(tests/'flow.cpp').read_text(encoding='utf-8-sig').split('    Frame(B,B);Frame();')[0]+(base/'flow.inc').read_text(encoding='utf-8-sig')
    (tmp/'phone_fixture.h').write_bytes((tests.parent/'phone_fixture.h').read_bytes())
    (tmp/'flow.cpp').write_text(flow+'\n#include "phone_fixture.h"\n',encoding='utf-8')
    cmd=(tests/'run.cmd').read_text(encoding='utf-8-sig')
    (tmp/'probe.cmd').write_text(cmd,encoding='ascii')
    p=subprocess.run([str(tmp/'probe.cmd')],cwd=tmp,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,creationflags=subprocess.IDLE_PRIORITY_CLASS|subprocess.CREATE_NO_WINDOW)
    result=p.stdout.decode(errors='replace')
    report='\n'.join(line for line in result.splitlines() if not line.startswith('PASS '))
    print(report)
    if p.returncode:raise SystemExit(p.returncode)
    # A moved split marker must not silently skip either suite.
    cases={line.split()[0] for line in report.splitlines() if line.startswith("P")}
    missing={f"P{i:02}" for i in range(1,14)}-cases
    if missing:raise SystemExit(f"Missing prompt checks {sorted(missing)}")
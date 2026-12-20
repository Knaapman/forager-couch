"""Probe payment and confirmation under simulated controller and inventory changes."""
from pathlib import Path
import tempfile, subprocess
base=Path(__file__).resolve().parent
src=base.parents[1]/'tools/gametest'
with tempfile.TemporaryDirectory(dir=base) as work:
    tmp=Path(work)
    bag=(src/"couch_bag_test/test.cpp").read_text(encoding='utf-8-sig')
    bag=bag.replace("bool nestedFairy=false;", """bool nestedFairy=false;
    bool absentCount=false, vaultFirst=false, knockout=false, phantomDebit=false, unwritten=false;""")
    bag=bag.replace("    int total=0;\n    for (const auto& cell:fake::grid)","""    if(fake::absentCount && fake::debits) { *result=Real(0);result->kind=kUndefined;return result; }
        if(fake::unwritten && fake::debits) return result;
        if(fake::phantomDebit && fake::debits) { *result=Real(0);return result; }
        int total=0;
        for (const auto& cell:fake::grid)""")
    bag=bag.replace("    ++fake::debits;\n    if(fake::nestedFairy)", """    ++fake::debits;
        if(fake::vaultFirst && fake::storedStone>0 && args[0]->real==1) {--fake::storedStone;return result;}
        if(fake::knockout) coop::home::Data().hp=0;
        if(fake::nestedFairy)""")
    bag=bag.replace('#include "couch_items.h"','#include "couch_items.h"\n#include "couch_home.h"')
    for injection in ('fake::absentCount &&', 'fake::unwritten &&', 'fake::phantomDebit &&', 'fake::vaultFirst &&', 'if(fake::knockout)'):
        if bag.count(injection)!=1:
            raise RuntimeError(f'Fault injection no longer matches bag fixture: {injection}')
    (tmp/'bag.cpp').write_text(bag,encoding='utf-8')
    meal=(src/"couch_meals_test/test.cpp").read_text(encoding='utf-8-sig').replace('../couch_bag_test/test.cpp','bag.cpp')
    meal=meal[:meal.index("    grid[0]={54,3};p.items[54]=2;")]+(base/"probes.inc").read_text(encoding='utf-8-sig')
    (tmp/'main.cpp').write_text(meal,encoding='utf-8')
    (tmp/'menu.cpp').write_text((src/"couch_bag_test/menu.cpp").read_text(encoding='utf-8-sig'),encoding='utf-8')
    cmd=(src/"couch_meals_test/run.cmd").read_text(encoding="utf-8-sig")
    cmd=cmd.replace(r'test.cpp ..\couch_bag_test\menu.cpp','main.cpp menu.cpp')
    (tmp/"probe.cmd").write_text(cmd,encoding='ascii')
    process=subprocess.run([str(tmp/'probe.cmd')],cwd=tmp,capture_output=True,text=True,
                   creationflags=subprocess.IDLE_PRIORITY_CLASS|subprocess.CREATE_NO_WINDOW)
    print(process.stdout, process.stderr)
    process.check_returncode()

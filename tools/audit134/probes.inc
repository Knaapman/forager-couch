    namespace ci=coop::couch_items;
    auto init=[&](int item=54,int total=1,int share=1){
        ci::CloseBag(1);ci::CloseBag(2);
        shared=true;bags=true;
        grid={};grid[0]={item,total};
        p.items.clear();if(share) p.items[item]=share;
        p.hp=1;p.energy=40;hostHp=2;hostEnergy=45;
        storedStone=debits=natives=0;
        tree[42]=2;mealHp=1;mealEnergy=30;
        absentCount=vaultFirst=rejectRemoval=invalidMeal=knockout=false;
    };
    auto details=[&](const char* label){
        const int id=grid[0].id;
        printf("%s stock=%d share2=%d vault=%d debits=%d natives=%d hp2=%.1f energy2=%.1f\n",label,
            grid[0].amount,p.items.count(id)?p.items.at(id):0,storedStone,debits,natives,double(p.hp),double(p.energy));
    };
    init();absentCount=rejectRemoval=true;
    ci::Meal(host);details("R1 bad after-count and rejected withdrawal");
    init(63);p.hp=0;absentCount=rejectRemoval=true;
    ci::TryFairy(host);details("R1 bottled fairy, same fault");
    init(84);absentCount=rejectRemoval=true;
    bool shot=ci::ConsumeArrow(host);printf("R1 arrow authorization=%d\n",shot);details("R1 arrow, same fault");
    init(1);vaultFirst=true;storedStone=1;
    ci::SupplyAction(host,2,1,1,1,couch_input::kLT);details("R2 vault-first mineral removal");
    init();knockout=true;ci::Meal(host);details("R3 knockout in payment callback");
    init(79,1,0);shared=false;invalidMeal=true;
    Select(79);details("R4 invalid rare metadata on P1 Items");
    init(79);shared=false;
    Select(79,0x009C6699);details("R5 alternate toolbar caller P2-only rare item");
    init(63);shared=false;
    Select(63,0x009D81AA);details("R5 automatic caller P2-only fairy");
    init(54,2,2);
    grid[0].amount=-1;
    ci::BagStep(host,pad,1,2);
    grid[0].amount=2;
    ci::HostMeal(host);details("R6 transient malformed amount then P1 meal");
    auto key=[&](unsigned pressed,unsigned extra=0,bool connected=true){
        auto report=pad;
        report.connected=connected;report.pressed=pressed;report.down=pressed|extra;
        ci::BagStep(host,report,1,2);
    };
    auto supplies=[&](){
        key(XINPUT_GAMEPAD_DPAD_UP);key(XINPUT_GAMEPAD_LEFT_THUMB);key(XINPUT_GAMEPAD_DPAD_LEFT);
    };
    init(79);supplies();key(couch_input::kLT);key(0);++epoch;key(couch_input::kLT);
    details("R7 two rare LT presses across focus epochs");
    init(79);supplies();key(XINPUT_GAMEPAD_A);key(couch_input::kLT,XINPUT_GAMEPAD_A);key(0,XINPUT_GAMEPAD_A);key(couch_input::kLT,XINPUT_GAMEPAD_A);
    details("R8 second LT while holding A");
    init(79,1,0);supplies();key(couch_input::kLT);key(0);bags=false;key(couch_input::kLT);
    details("R9 rare LT confirmed across split-mode change");
    init(79,1,1);
    auto hostPress=[&](unsigned button){
        auto report=pad;
        report.connected=true;report.pressed=report.down=button;
        ci::BagStep(host,report,1,1);
    };
    hostPress(XINPUT_GAMEPAD_DPAD_UP);hostPress(XINPUT_GAMEPAD_LEFT_THUMB);hostPress(XINPUT_GAMEPAD_DPAD_LEFT);
    hostPress(couch_input::kLT);hostPress(0);bags=false;hostPress(couch_input::kLT);
    details("R9b P1 two LT, P2-only stack switched to shared during hold");
    printf("R9b hp1=%.1f energy1=%.1f\n",hostHp,hostEnergy);
    init();supplies();key(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_START);details("R10 A + Start");
    init(54,2,1);supplies();ci::HostMeal(host);key(XINPUT_GAMEPAD_A);details("control simultaneous split meals");
    init();ci::Meal(host);ci::HostMeal(host);details("control last meal");
    init();grid[0]={54,3};p.items[54]=2;
    auto sidePress=[&](unsigned button){
        auto report=pad;report.pressed=report.down=button;
        ci::SideStep(host,report,1);
    };
    sidePress(XINPUT_GAMEPAD_DPAD_UP);
    Select(54);sidePress(XINPUT_GAMEPAD_X);details("control stale P1 side transfer after P2 Items meal");
    ci::SideStep(host,pad,0);
    init();bags=false;
    ci::HostMeal(host);details("R11 P1 consumes last berry with remembered split in shared mode");
    grid[0]={54,1};bags=true;
    ci::Meal(host);details("R11 P1 reacquires berry before next clamp, split re-enabled, P2 quick meal");
    return 0;
}

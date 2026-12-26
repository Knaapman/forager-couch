// Called inside run() with only the temporary LOCALAPPDATA tree.
namespace party=coop::party;
slotNumber=7;
room=yyc::kRoomGame;
home::Config()={};
const auto site=root/"Forager"/"saveData7", native=site/"Data.cin";
CHECK(fs::create_directories(site/"Zones"));
put(native,worldBytes("party A"));
put(site/"Zones"/"Forager.main.cin",worldBytes("party zone"));
const auto balance=profiles/"balance.txt", measure=profiles/"party-measure.txt";
put(balance,"v1 25 75 0 9 0\n");
home::Config()=home::LoadConfig();
CHECK(home::Config().measure==1 && home::Config().combat.normal==25);
home::Config().measure=0;
home::SaveSettings();
CHECK(!home::LoadConfig().measure && readBytes(measure)=="v1 0\n");
CHECK(readBytes(balance)=="v1 25 75 0 9 0\n");
home::Config().measure=1;
home::SaveSettings();
CHECK(home::LoadConfig().measure==1 && readBytes(balance)=="v1 25 75 0 9 0\n");
put(measure,"v1 2\n");
notices=0;
home::SaveSettings();
CHECK(notices==1 && !home::LoadConfig().measure && readBytes(measure)=="v1 2\n");
CHECK(fs::remove(measure));
std::cout<<"PASS party measurement defaults on, opt-out persists separately and invalid preferences stay untouched\n";

{
    const auto optionsPath=profiles/"party-options.txt";
    CHECK(!home::StorePersonal(0,{}) && !home::StorePersonal(5,{}) && !home::StorePersonal(3,{3}));
    CHECK(!fs::exists(optionsPath));
    for(int s=1;s<=4;++s) CHECK(home::StorePersonal(s,{s%3,s==1,s==3,s!=4}));
    const auto prefs=home::Config().personal;
    CHECK(home::LoadConfig().personal==prefs && !prefs[3].production && prefs[0].compact && prefs[2].goals);
    const auto valid=readBytes(optionsPath);
    for(const std::string bad:{"v1 1 1 1","v1 0 0 -1 0","v2 0 0 0 0","v1 3 0 1 1"}) {
        put(optionsPath,bad);
        CHECK(!home::StorePersonal(1,{}) && readBytes(optionsPath)==bad && home::Config().personal==prefs);
        CHECK(home::LoadConfig().personal==home::Preferences{});
    }
    put(optionsPath,valid);
    CHECK(home::StorePersonal(4,{}) && home::LoadConfig().personal[3]==home::Personal{});
    std::cout<<"PASS per-seat options load independently and reject missing fields, invalid seats, versions and values\n";
}

{
    const auto belts=profiles/"party-belts.txt";
    CHECK(!fs::exists(belts));
    CHECK(!home::StorePins(0,{54}) && !home::StorePins(5,{54}));
    CHECK(!home::StorePins(1,{54,54}) && !home::StorePins(2,{55,0,88}));
    CHECK(!home::StorePins(3,{89}) && !home::StorePins(4,{63}) && !fs::exists(belts));
    CHECK(home::StorePins(3,{55,54,88,69,82}) && home::StorePins(2,{54,60}));
    CHECK(home::StorePins(1,{83}) && home::StorePins(4,{88}));
    const auto chosen=home::Config().pins;
    CHECK(home::LoadConfig().pins==chosen && chosen[2][4]==82 && chosen[0][0]==83);
    const auto valid=readBytes(belts);
    for(const std::string& bad:{valid+"extra",valid.substr(0,22),std::string("v2 88 0 0 0 0\n"),
                              std::string("v1 89 0 0 0 0\n")+valid.substr(14)}) {
        put(belts,bad);
        CHECK(home::LoadConfig().pins==coop::belt::Sheet{});
        CHECK(!home::StorePins(1,{}) && readBytes(belts)==bad && home::Config().pins==chosen);
    }
    put(belts,valid);
    CHECK(home::StorePins(3,{}) && home::LoadConfig().pins[2]==coop::belt::Pins{});
    CHECK(home::Config().pins[3]==chosen[3] && home::Config().pins[0]==chosen[0]);
    std::cout<<"PASS four independent food preferences persist, reject invalid items and preserve unreadable settings\n";
}

const auto p2=partner(1),p3=partner(2),p4=partner(3);
home::BeginFrame(nullptr);
const auto oldPath=home::path, partyPath=home::partyPath;
CHECK(oldPath.filename().string().find("player2-")==0);
CHECK(partyPath.filename().string().find("party-")==0);
finishWith(p3);
home::BeginFrame(nullptr);
finishWith(p2);
const auto oldCurrent=readBytes(oldPath), oldPrevious=readBytes(fs::path(oldPath).concat(".previous"));
CHECK(!fs::exists(partyPath));
home::BeginFrame(nullptr);
verify(p2);
CHECK(&home::Data()==&home::Data(2));
{
    party::Scope third(3);
    verify({});
    home::Data()=p3;
    home::Dirty();
    {
        party::Scope fourth(4);
        verify({});
        home::Data()=p4;
        home::Dirty();
    }
    verify(p3);
}
verify(p2);
{
    home::ProfileLock competing;
    home::Flush();
    CHECK(home::dirty && !fs::exists(partyPath));
}
home::Flush();
CHECK(!home::dirty && home::expanded && home::path==partyPath && !home::expanding);
const auto partyFirst=readBytes(partyPath);
CHECK(partyFirst.find("party-v1\nseat 2\n")==0);
CHECK(readBytes(oldPath)==oldCurrent && readBytes(fs::path(oldPath).concat(".previous"))==oldPrevious);
home::EndSession();
const auto checkSeat=[](int seat,const home::Partner& expected) {
    party::Scope scope(seat);
    CHECK(&home::Data()==&home::Data(seat));
    verify(expected);
};
for(int seat:{2,3,4}) checkSeat(seat,{});
home::BeginFrame(nullptr);
CHECK(home::path==partyPath);
checkSeat(2,p2);checkSeat(3,p3);checkSeat(4,p4);
std::cout<<"PASS migrate v1 P2 to one atomic P2-P4 file, retry lock, preserve rollback files and restore all scopes\n";

party::Bind(2,1);party::Bind(3,2);party::Bind(4,3);
party::Leave(3);
party::Bind(3,0);
auto dead=p4;
dead.hp=0;
dead.items[1]=7;
home::Data(4)=dead;
home::Dirty(4);
home::Flush();
CHECK(!home::dirty && readBytes(home::Previous())==partyFirst);
home::BeforeJoin();
CHECK(!home::backupWarned);
int captured=0;
for(const auto& item:fs::directory_iterator(archives)) {
    const auto copy=item.path()/"Profiles"/partyPath.filename();
    if(!fs::exists(copy)) continue;
    CHECK(readBytes(copy)==readBytes(partyPath));
    CHECK(readBytes(item.path()/"saveData7"/"Data.cin")==readBytes(native));
    ++captured;
}
CHECK(captured==1);
party::Clear();
put(native,worldBytes("party solo save"));
home::EndSession();
home::BeginFrame(nullptr);
CHECK(home::path==partyPath && readBytes(home::Previous())==partyFirst);
checkSeat(2,p2);checkSeat(3,p3);checkSeat(4,dead);
CHECK(readBytes(oldPath)==oldCurrent);
std::cout<<"PASS device reassignment, disconnected guests, zero HP, shares, paired backup and solo metadata update\n";

room=14;
home::BeginFrame(nullptr);
home::Data(3).x=450;
home::Dirty(3);
home::Flush();
home::Data(4).x=321;
home::Dirty(4);
home::Flush();
home::EndSession();
room=yyc::kRoomGame;
home::BeginFrame(nullptr);
auto third=p3,fourth=dead;
third.x=third.y=fourth.x=fourth.y=0;
checkSeat(2,p2);checkSeat(3,third);checkSeat(4,fourth);
home::EndSession();
std::cout<<"PASS two successive dungeon flushes never leak room coordinates to the island or reset an absent guest\n";

const auto complete=readBytes(partyPath);
for(const std::string bad:{complete.substr(0,complete.size()-6),complete+"extra",
                            std::string(complete).replace(complete.find("seat 4"),6,"seat 3"),
                            std::string(complete).replace(complete.find("seat 2"),6,"seat 1"),
                            std::string(complete).replace(complete.find("end"),3,"world 123\nend")}) {
    put(partyPath,bad);
    home::BeginFrame(nullptr);
    CHECK(home::blocked);
    for(int seat:{2,3,4}) checkSeat(seat,{});
    home::EndSession();
    CHECK(readBytes(partyPath)==bad && readBytes(oldPath)==oldCurrent);
}
put(partyPath,complete);
home::BeginFrame(nullptr);
home::Data(4).hp=100;
home::Dirty(4);
home::Flush();
CHECK(home::dirty && readBytes(partyPath)==complete);
home::Data(4)=p4;
home::Flush();
CHECK(!home::dirty);
home::EndSession();
std::cout<<"PASS reject damaged, duplicated, reordered and nested world records, retry invalid guest stats without partial save\n";

put(native,worldBytes("party B"));
home::BeginFrame(nullptr);
CHECK(home::partyPath!=partyPath);
for(int seat:{2,3,4}) checkSeat(seat,{});
home::Data(4)=p2;
home::Dirty(4);
const auto partyB=home::partyPath;
home::EndSession();
home::BeginFrame(nullptr);
CHECK(home::path==partyB);
checkSeat(2,{});checkSeat(3,{});checkSeat(4,p2);
home::EndSession();
put(native,worldBytes("party solo save"));
home::BeginFrame(nullptr);
CHECK(home::path==partyPath);
checkSeat(2,p2);checkSeat(3,third);checkSeat(4,p4);
home::EndSession();
std::cout<<"PASS reused slot and return to first world restore the correct three guests independently\n";

const auto validParty=readBytes(partyPath);
home::BeginFrame(nullptr);
home::Data(3)=p4;
home::Dirty(3);
put(partyPath,"external copy");
home::EndSession();
CHECK(readBytes(partyPath)=="external copy" && readBytes(oldPath)==oldCurrent);
int recovered=0;
for(const auto& item:fs::directory_iterator(recovery)) {
    if(item.path().filename().string().find("party-recovery-")!=0) continue;
    home::Guests savedGuests{};
    uint64_t bound=1;
    CHECK(home::ParseRecord(readBytes(item.path()),savedGuests,true,&bound));
    CHECK(!bound && savedGuests[1].items==p4.items && savedGuests[2].items==p4.items);
    ++recovered;
}
CHECK(recovered==1);
put(partyPath,validParty);
home::BeginFrame(nullptr);
checkSeat(3,third);
home::EndSession();
std::cout<<"PASS external party edits are preserved, failed final writes rescued together without automatic import\n";

// No guest is dirty, but the game changed the slot while a profile writer
// held the lock. A lost world association must be recoverable too.
home::BeginFrame(nullptr);
put(native,worldBytes("new solo save"));
{
    home::ProfileLock competing;
    CHECK(competing.handle!=INVALID_HANDLE_VALUE);
    home::Flush();
    CHECK(home::stampPending && !home::dirty);
    home::EndSession();
}
CHECK(!home::stampPending && readBytes(partyPath)==validParty);
int matchingRescues=0;
for(const auto& item:fs::directory_iterator(recovery)){
    if(item.path().filename().string().find("party-recovery-")!=0) continue;
    home::Guests copy{};
    uint64_t bound=1;
    CHECK(home::ParseRecord(readBytes(item.path()),copy,true,&bound) && !bound);
    if(copy[0].items==p2.items && copy[1].items==third.items && copy[2].items==p4.items)
        ++matchingRescues;
}
CHECK(matchingRescues==1);
put(native,worldBytes("party solo save"));
home::BeginFrame(nullptr);
checkSeat(3,third);
CHECK(home::path==partyPath && !home::blocked);
home::EndSession();
std::cout<<"PASS failed solo world stamp update preserves all three guest records for recovery\n";

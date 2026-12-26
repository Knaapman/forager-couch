// Simulated menu content and controller edges through the shipped panels.
// No native purchase, GameMaker runtime or installation files are needed.
namespace parity {
namespace ci=coop::couch_items;
namespace party=coop::party;
namespace home=coop::home;
namespace skills=coop::couch_skills;
namespace quests=coop::couch_requests;
namespace craft=coop::couch_craft;
namespace gui=coop::gui;
constexpr unsigned up=XINPUT_GAMEPAD_DPAD_UP,down=XINPUT_GAMEPAD_DPAD_DOWN;
constexpr unsigned left=XINPUT_GAMEPAD_DPAD_LEFT,right=XINPUT_GAMEPAD_DPAD_RIGHT;
constexpr unsigned a=XINPUT_GAMEPAD_A,b=XINPUT_GAMEPAD_B,x=XINPUT_GAMEPAD_X;
constexpr unsigned l3=XINPUT_GAMEPAD_LEFT_THUMB,r3=XINPUT_GAMEPAD_RIGHT_THUMB;
constexpr unsigned lb=XINPUT_GAMEPAD_LEFT_SHOULDER,rb=XINPUT_GAMEPAD_RIGHT_SHOULDER;
constexpr unsigned start=XINPUT_GAMEPAD_START,lt=couch_input::kLT;
int Lane(){return party::Lane(fake::menuSeat);}
std::string Title(){return "p"+std::to_string(fake::menuSeat);}
void ClearDraw(){fake::drawnLines.clear();fake::drawnIcons.clear();}
bool Has(const std::string& line){
    return std::find(fake::drawnLines.begin(),fake::drawnLines.end(),line)!=fake::drawnLines.end();
}
bool Icon(int sprite,int index=0){
    return std::count(fake::drawnIcons.begin(),fake::drawnIcons.end(),std::make_pair(sprite,index))==1;
}
couch_input::Pad Report(unsigned key){
    couch_input::Pad report{};
    report.connected=true;
    report.slot=fake::menuSeat-1;
    report.down=report.pressed=key;
    return report;
}
void Draw(){
    ClearDraw();
    ci::DrawBag(fake::host,false,Lane());
}
void Tap(unsigned key){
    CHECK(ci::BagStep(fake::host,Report(key),1,Lane()));
    Draw();
}
void Close(){ci::CloseBag(Lane());}
void Skills(){
    // Independent coordinate oracle. Read four states at every index and
    // exercise four directions on every cell including the centre seams.
    constexpr int grid[8][8]={
        {15,14,13,12,28,29,30,31},{11,10,9,8,24,25,26,27},
        {7,6,5,4,20,21,22,23},{3,2,1,0,16,17,18,19},
        {35,34,33,32,48,49,50,51},{39,38,37,36,52,53,54,55},
        {43,42,41,40,56,57,58,59},{47,46,45,44,60,61,62,63}};
    std::array<skills::Copy,64> labels{};
    for(int id=0;id<64;++id) labels[id]={"name "+std::to_string(id),{"benefit "+std::to_string(id)}};
    auto render=[&](const skills::Page& p){
        ClearDraw();
        skills::Draw(p,Lane(),0,0,1,0,[](double,double,int){},
            [](double px,double py,const std::string& line,double scale,int,int=gui::kAlignLeft){
                CHECK(px>=0 && px<=428 && py>=0 && py<=414 && scale>0);
                fake::drawnLines.push_back(gui::SeatText(line,fake::menuSeat));
            },labels);
    };
    const int originalPoints=fake::points;
    fake::points=3;
    for(int row=0;row<8;++row) for(int col=0;col<8;++col){
        const int id=grid[row][col];
        CHECK(skills::Column(id)==col && skills::Row(id)==row && skills::SkillAt(col,row)==id);
        for(int state:{-1,0,1,2}){
            fake::tree.fill(-1);
            fake::tree[id]=state;
            skills::Page p;
            skills::Open(p,fake::host,id);
            CHECK(p.tree.valid && p.tree.states[id]==state && p.tree.Revealed(id)==(state>0));
            render(p);
            CHECK(Has("team skills  "+Title()) && Has("shared points 3"));
            CHECK(Has(labels[id].name)==(state>0) && Has(labels[id].lines[0])==(state>0));
            CHECK(Icon(1261,id)==(state>0) && fake::drawnIcons.size()==size_t(state>0));
            CHECK(Has("team learned")==bool(state==2) && Has("available")==bool(state==1));
            CHECK(Has("no revealed skill")==bool(state<=0) && p.drawn==(state>0));
            skills::Step(p,fake::host,Lane(),Report(a));
            CHECK(p.charge==int(state==1));
            home::CancelDecision(Lane());
        }
        for(unsigned key:{left,right,up,down}){
            const int nx=col+(key==right)-(key==left),ny=row+(key==down)-(key==up);
            const int target=nx>=0 && nx<8 && ny>=0 && ny<8?grid[ny][nx]:id;
            fake::tree.fill(1);
            skills::Page p;
            skills::Open(p,fake::host,id);
            skills::Step(p,fake::host,Lane(),Report(key));
            CHECK(p.skill==target);
            if(target==id) continue;
            for(int hidden:{-1,0}){
                fake::tree[target]=hidden;
                skills::Open(p,fake::host,id);
                skills::Step(p,fake::host,Lane(),Report(key));
                CHECK(p.skill==id);
                render(p);
                CHECK(fake::drawnIcons.size()==63 && !Icon(1261,target));
            }
        }
        // A saved cursor on an unrevealed node returns to a visible one.
        fake::tree.fill(0);
        const int only=(id+23)%64;
        fake::tree[only]=2;
        skills::Page p;
        skills::Open(p,fake::host,id);
        CHECK(p.skill==only);
        render(p);
        CHECK(!Has(labels[id].name) && Has(labels[only].name) && Icon(1261,only));
    }
    CHECK(fake::points==3);
    fake::tree={};
    fake::points=originalPoints;
}
void GearAndFeats(){
    constexpr int bounds[]={0,11,17,26,41};
    constexpr const char* sections[]={"tools and weapons","accessories","seals","artifacts"};
    for(int phase:{0,1}){
        fake::equipment.resize(41);
        for(int i=0;i<41;++i) fake::equipment[i]=(i+phase)%2?114+i:-4;
        for(int i=0;i<103;++i){
            fake::featUnlocked[i]=(i+phase)%2;
            fake::featProgress[i]=i%101;
        }
        Tap(up);Tap(lt);
        for(int section=0;section<4;++section){
            const int first=bounds[section],end=bounds[section+1];
            int visible=0;
            for(int i=first;i<end;++i) visible+=fake::equipment[i]>0;
            const std::string summary=std::string(sections[section])+" "+std::to_string(visible)+"/"+std::to_string(end-first);
            for(int i=first;i<end;++i){
                if(i!=first) Tap(right);
                CHECK(ci::BookmarkBag(Lane()).gearSlot==i);
                CHECK(Has(Title()+" team gear") && Has("b backpack") && Has(summary));
                CHECK(Has("treasures 4/46") && Has("lands 3/49") && Has("x feats"));
                CHECK(Has("undiscovered gear")==bool(fake::equipment[i]<0));
                CHECK(Has("sample "+std::to_string(114+i))==bool(fake::equipment[i]>0));
                CHECK(int(fake::drawnIcons.size())==visible);
                for(int j=first;j<end;++j) CHECK(Icon(10114+j)==bool(fake::equipment[j]>0));
            }
            for(int i=first+1;i<end;++i) Tap(left);
            Tap(rb);
        }
        CHECK(ci::BookmarkBag(Lane()).gearSlot==0);
        const int initialReads=fake::featNameReads;
        int known=0;
        Tap(x);
        for(int id=0;id<103;++id){
            if(id) Tap(right);
            bool visible=fake::featUnlocked[id]!=0;
            known+=visible;
            const auto& page=ci::panels[Lane()-1].feats;
            CHECK(page.state.valid && page.selection==id && ci::BookmarkBag(Lane()).feat==id);
            CHECK(std::abs(page.state.entries[id].progress-(id%101)/100.)<1.e-6);
            CHECK(Has(Title()+" team feats") && Has("b gear"));
            CHECK(Has("task "+std::to_string(id)));
            CHECK(Has("goal "+std::to_string(id))==visible && Has("????")==!visible);
            CHECK(Icon(463,id)==visible && Has("reward")==visible && fake::featNameReads==initialReads+known);
            const int first=(id/24)*24,end=(std::min)(103,first+24);
            CHECK(int(fake::drawnIcons.size())==end-first+int(visible));
            for(int row=first;row<end;++row) CHECK(Icon(fake::featUnlocked[row]?1264:1265,row));
        }
        Tap(b);CHECK(Has(Title()+" team gear"));
        Tap(b);CHECK(Has(Title()+" backpack"));
        Close();
    }
    fake::equipment.clear();
    fake::featUnlocked={};
    fake::featProgress={};
    fake::featUnlocked[102]=2;
    Tap(up);Tap(lt);
    CHECK(Has("gear unavailable") && fake::drawnIcons.empty());
    Tap(x);
    CHECK(Has("feats unavailable") && fake::drawnIcons.empty());
    fake::featUnlocked[102]=0;
    for(int tick=0;tick<30;++tick) Tap(0);
    CHECK(Has("task 0") && Has("????") && !Has("goal 0") && !Icon(463,0));
    fake::featUnlocked[0]=1;
    for(int tick=0;tick<30;++tick) Tap(0);
    CHECK(Has("task 0") && Has("goal 0") && Has("reward") && Icon(463,0));
    fake::featUnlocked[0]=0;
    for(int tick=0;tick<30;++tick) Tap(0);
    CHECK(Has("????") && !Has("reward") && !Icon(463,0) && !Has("goal 0"));
    Close();
}
void Inventory(){
    for(int first=0;first<fake::menuItems;first+=39){
        fake::grid={};
        const int n=(std::min)(39,fake::menuItems-first);
        for(int j=0;j<n;++j) fake::grid[j]={first+j,j+1};
        fake::grid[39]={first,4}; // a split stack must appear once at the summed count
        Tap(up);Tap(start);
        for(int j=0;j<n;++j){
            if(j) Tap(rb);
            const int item=first+j;
            const auto& detail=ci::PackFor(Lane()).detail;
            CHECK(detail.item==item && detail.total==(j?j+1:5));
            CHECK(Has(Title()+" details") && Has("sample "+std::to_string(item)) && Icon(10000+item));
            const int cents=item*25;
            const std::string price=std::to_string(cents/100)+(cents%100==0?std::string{}:
                cents%100==50?std::string(".5"):"."+std::to_string(cents%100));
            CHECK(Has("value "+price+" C") && Has("total "+std::to_string(detail.total)));
        }
        Tap(rb);CHECK(ci::PackFor(Lane()).detail.item==first);
        Tap(lb);CHECK(ci::PackFor(Lane()).detail.item==first+n-1);
        Close();
    }
    // Unknown or invalid metadata can never masquerade as a valid price.
    fake::grid={};
    fake::grid[0]={54,1};
    fake::grid[1]={fake::menuItems,1};
    fake::noPrice=true;
    Tap(up);Tap(start);
    CHECK(Has("sample 54") && ci::ValueLabel(fake::host,54).empty());
    Tap(rb);
    CHECK(Has("item "+std::to_string(fake::menuItems)) && fake::drawnIcons.empty());
    CHECK(ci::ValueLabel(fake::host,fake::menuItems).empty());
    fake::noPrice=false;
    Close();
}
void Requests(){
    // Keep four independent panels open while a single NPC request is
    // shared, revalidated against live stock, pinged and eventually lost.
    craft::Reset();
    party::ChangeSignalRoom(-1);
    party::ChangeSignalRoom(yyc::kRoomGame);
    fake::grid={};
    fake::grid[0]={54,2};fake::grid[1]={54,1};
    fake::requestCount=1;fake::requestItem=54;fake::requested=7;
    fake::reqLength=2;fake::spoken=true;fake::unloaded=false;
    for(int tile=0;tile<49;++tile){
        yyc::npc.x=192*(tile%7)+191;
        fake::npcY=192*(tile/7);
        const auto entries=quests::Nearby(fake::host);
        CHECK(entries.size()==1 && entries[0].tile==tile);
    }
    yyc::npc.x=1344;
    CHECK(quests::Nearby(fake::host).empty());
    fake::spoken=false;
    yyc::npc.x=959;fake::npcY=577; // E4, at a tile edge
    auto each=[](auto fn){
        for(int seat=1;seat<=4;++seat){
            party::Scope scope(seat);
            fake::menuSeat=seat;
            fn(seat);
        }
    };
    auto checkTeam=[&](const std::string& expected){
        CHECK(quests::team.progress==expected);
        each([&](int seat){
            CHECK(craft::Progress(Lane(),0)==expected);
            home::Config().personal[seat-1].goals=false;
            CHECK(craft::Progress(Lane(),0).empty());
            home::Config().personal[seat-1].goals=true;
        });
    };
    auto refresh=[](){
        for(int i=0;i<60;++i) craft::Observe(fake::host,fake::guest,false);
    };
    const int conversations=fake::conversations;
    each([](int seat){
        Tap(up);Tap(l3);Tap(right);
        CHECK(Has("no nearby requests") && !Has("r3 team goal") && !Has("x ping"));
        Tap(r3);Tap(x);
        CHECK(!quests::team.row.id && !ci::panels[Lane()-1].favorites.open);
        double px=0,py=0;
        CHECK(!party::Ping(seat,yyc::kRoomGame,px,py));
    });
    fake::spoken=true;
    each([](int seat){
        // A request discovered on a button press must be shown first.
        Tap(r3);
        CHECK(!quests::team.row.id && Has("sample 54") && Has("3 / 7") && Has("island e4"));
        CHECK(Has(Title()+" requests") && Has("r3 team goal") && Has("x ping"));
        const auto marker=coop::couch_land::Marker(Lane());
        auto inert=[&](couch_input::Pad report){
            CHECK(ci::BagStep(fake::host,report,1,Lane()));
            CHECK(!quests::team.row.id && party::signals[seat].room==-1);
            CHECK(coop::couch_land::Marker(Lane())==marker);
        };
        for(unsigned action:{a,x,r3}){
            auto report=Report(action);
            report.down|=lt;
            inert(report); // LT already held when a different edge arrives
            report=Report(action);
            report.connected=false;
            inert(report);
            home::nativeOverlayHidden=true;
            inert(Report(action));
            home::nativeOverlayHidden=false;
        }
        for(unsigned chord:{a|x,a|r3,r3|x}) inert(Report(chord));
        Tap(a);CHECK(coop::couch_land::Marker(Lane())!=marker && !quests::team.row.id);
        Tap(a);CHECK(coop::couch_land::Marker(Lane())==marker && !quests::team.row.id);
        Tap(r3);
        CHECK(Has("r3 clear goal") && quests::team.row.id==888);
        CHECK(quests::team.row.item==54 && quests::team.row.need==7 && quests::team.row.tile==25);
        Tap(x);
        const auto& signal=party::signals[seat];
        CHECK(signal.room==yyc::kRoomGame && signal.generation==party::roster[seat].generation);
        const auto now=signal.sent;
        const auto room=yyc::kRoomGame;
        double px=0,py=0;
        CHECK(party::Ping(seat,room,px,py,now) && px==959 && py==577);
        CHECK(!party::Mark(seat,room,1,1,now+std::chrono::milliseconds(499)));
        CHECK(party::Ping(seat,room,px,py,now+std::chrono::milliseconds(4999)) && px==959 && py==577);
        CHECK(!party::Ping(seat,room,px,py,now+std::chrono::milliseconds(5000)));
        CHECK(!party::Ping(seat,room+1,px,py,now));
        if(seat!=4) {Tap(r3);CHECK(!quests::team.row.id && Has("r3 team goal"));}
    });
    checkTeam("e4   need 4 sample 54");
    fake::grid[1].amount=5;
    refresh();
    checkTeam("e4   ready   sample 54");
    fake::available=false;refresh();
    CHECK(quests::team.row.id==888);checkTeam("");
    fake::available=true;
    fake::grid[0].amount=1;refresh();
    checkTeam("e4   need 1 sample 54");
    party::ChangeSignalRoom(-1);party::ChangeSignalRoom(yyc::kRoomGame);
    home::Config().hud=false;
    each([](int seat){
        Tap(x);
        CHECK(!Has("x ping") && party::signals[seat].room==-1 && Has("r3 clear goal"));
    });
    home::Config().hud=true;
    // An updated request cannot silently receive a ping or become the
    // team bookmark in place of the old one.
    fake::requested=8;
    each([](int seat){
        Tap(seat%2?r3:x);
        CHECK(Has("6 / 8") && !Has("r3 clear goal") && quests::team.row.need==7);
        CHECK(party::signals[seat].room==-1);
    });
    refresh();CHECK(!quests::team.row.id);checkTeam("");
    each([](int seat){
        Tap(x);
        CHECK(party::signals[seat].room==yyc::kRoomGame);
    });
    double px=0,py=0;
    party::Leave(3);party::Bind(3,2);
    CHECK(!party::Ping(3,yyc::kRoomGame,px,py) && party::Ping(4,yyc::kRoomGame,px,py));
    for(int cause=0;cause<7;++cause){
        fake::menuSeat=4;
        party::Scope scope(4);
        Tap(0);Tap(r3);
        CHECK(quests::team.row.id==888);
        switch(cause){
            case 0:fake::spoken=false;break;
            case 1:fake::unloaded=true;break;
            case 2:fake::reqLength=1;break;
            case 3:fake::requestItem=55;break;
            case 4:yyc::npc.x=960;break;
            case 5:fake::requested=0;break;
            case 6:fake::area=9;break;
        }
        refresh();CHECK(!quests::team.row.id && quests::team.progress.empty());
        fake::spoken=true;fake::unloaded=false;fake::reqLength=2;fake::requestItem=54;
        yyc::npc.x=959;fake::requested=8;fake::area=yyc::kRoomGame;
    }
    each([](int){Close();});
    CHECK(fake::conversations==conversations && fake::grid[0].amount==1 && fake::grid[1].amount==5);
    puts("PASS P1-P4 request goal and NPC ping use spoken NPC, exact tile, coordinates, shared stock and personal HUD choice");
    puts("PASS hidden, disconnected, held-trigger and mixed request actions cannot change an objective, marker or ping");
    puts("PASS stale requests, unknown stock, invalid rows, moved NPCs, room change, ping lifetime and pad replacement fail safely");
}
void Run(){
    fake::menuSurvey=true;
    fake::dispatch=fake::available=true;
    fake::menu=fake::shared=fake::fallen=false;
    fake::area=yyc::kRoomGame;
    fake::grid={};fake::grid[0]={54,1};
    fake::height=2;
    party::Clear();party::combat={};party::game={};party::game.online=15;
    for(int seat=1;seat<=4;++seat) party::Bind(seat,seat-1);
    home::nativeOverlayHidden=false;
    home::Config().personal={};
    home::Config().hud=true;
    const int spent=fake::debits,purchased=fake::purchases;
    ci::metadata.clear();
    for(int seat=1;seat<=4;++seat){
        party::Scope scope(seat);
        fake::menuSeat=seat;
        Close();
        Tap(up);Tap(r3);CHECK(Has("lb   1 / 6   rb"));
        Tap(lb);CHECK(Has("lt+r3   ping your spot") && Has("requests   r3 team goal"));
        Tap(lb);CHECK(Has("lt+a   vault or market") && Has("sale coins drop near p1"));
        Tap(rb);Tap(rb);CHECK(Has("lb   1 / 6   rb"));
        Close();
        Skills();
        GearAndFeats();
        Inventory();
    }
    puts("PASS six controller help pages wrap both ways and explain trading, pings and group goals on every seat");
    puts("PASS P1-P4 skill parity at all 64 nodes, four visibility states, every grid edge and hidden bookmarks");
    puts("PASS P1-P4 41 gear slots and 103 feats each hidden and revealed, native icons, requirements, progress and rewards");
    puts("PASS P1-P4 319 synthetic item rows including zero and fractional prices, quantities, duplicate stacks and wrapping");
    Requests();
    for(int reader:{3,4}) {
        party::Scope scope(reader);
        fake::menuSeat=reader;
        Tap(up);
        CHECK(ci::BagOpen(2) && !TravelBlockedByPanel(2));
        for(int other:{2,7-reader}){
            party::Scope visit(other);
            CHECK(TravelBlockedByPanel(1) && TravelBlockedByPanel(2));
            CHECK(party::Seat()==other);
        }
        party::Leave(2);
        CHECK(TravelBlockedByPanel(1) && party::Seat()==reader);
        Close();
        CHECK(!TravelBlockedByPanel(1));
        party::Bind(2,1);
    }
    puts("PASS all joined guest panels block shared doors until closed, even without P2");
    CHECK(fake::debits==spent && fake::purchases==purchased);
    fake::menuSurvey=false;
}
} // namespace parity

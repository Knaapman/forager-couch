    for(int hide:{0,1,3,59}) {
        Reset();fake::menu=false;fake::piece=132;fake::stationX=149;fake::usable=true;
        fake::wallet=100;fake::charge=11;fake::animalGap=10;fake::animalAlpha=1;
        yyc::puzzle.x=b.x+9;
        Frame();Frame();Frame();
        int seen=0,hidden=0;
        const int before=fake::specials;
        for(int step=1;step<=60;++step) {
            const bool clear=step<=59-hide;
            gui::ContextHints ambient(clear);
            Frame(0,A);
            for(const auto& row:gui::rows) if(row.value.find("hold a   slots")!=std::string::npos) {
                if(clear) ++seen; else ++hidden;
            }
        }
        CHECK(seen==59-hide && !hidden);
        CHECK(fake::specials-before==(hide?0:1) && fake::wallet==(hide?100:89));
        std::printf("P12 raw P2 hold omitted last %d warnings: visible rows=%d hidden rows=%d charged=%d native calls=%d\n",hide,seen,hidden,100-int(fake::wallet),fake::specials-before);
    }
    for(int hide:{0,1}) {
        Reset();fake::menu=false;fake::piece=0;fake::stationX=149;
        fake::chestKind=150;fake::chestSprite=1001;fake::grounded=fake::usable=true;
        yyc::chest.x=b.x+10;Frame();Frame();Frame();Frame(0,A);
        CHECK(gui::Has("a again   use 1 key",true));
        const int before=fake::opened;
        int shown=0;
        {
            gui::ContextHints ambient(!hide);
            Frame();
            shown=gui::Has("a again   use 1 key",true);
            Frame(0,A);
        }
        CHECK(shown==!hide && fake::opened-before==!hide);
        std::printf("P13 raw P2 expired visibility=%d prior rows=%d native opens=%d\n",hide,shown,fake::opened-before);
        if(hide) {
            Frame();
            CHECK(gui::Has("a again   use 1 key",true));
            Frame(0,A);
            CHECK(fake::opened==before+1);
        }
    }
}

#pragma once
#include "couch_home.h"
#include "gui.h"

#ifdef COUCH_FOUR
namespace coop::preferences {
struct Page {bool open=false; int row=0,axis=0,error=0;};
inline void Step(Page& page,int owner,const couch_input::Pad& pad) {
    if(pad.pressed&(XINPUT_GAMEPAD_B|couch_input::kLT)) {page={};return;}
    if(page.error) --page.error;
    const int axis=pad.y<-.6?-1:pad.y>.6?1:0;
    int delta=page.axis==axis?0:axis;
    page.axis=axis;
    if(pad.pressed&XINPUT_GAMEPAD_DPAD_UP) delta=-1;
    if(pad.pressed&XINPUT_GAMEPAD_DPAD_DOWN) delta=1;
    const int count=owner==1?4:5;
    if(delta) {page.row=(page.row+count+delta)%count;return;}
    const int seat=party::Owner(owner);
    if(!party::Valid(seat) || !pad.connected || pad.pressed!=pad.down || home::nativeOverlayHidden) return;
    const bool prev=pad.pressed==XINPUT_GAMEPAD_DPAD_LEFT;
    if(!prev && pad.pressed!=XINPUT_GAMEPAD_DPAD_RIGHT && pad.pressed!=XINPUT_GAMEPAD_A) return;
    auto options=home::Config().personal[seat-1];
    switch(page.row) {
        case 0: options.compact=!options.compact;break;
        case 1: options.vibration=(options.vibration+(prev?2:1))%3;break;
        case 2: options.goals=!options.goals;break;
        case 3: options.production=!options.production;break;
        case 4:
            if(seat>1) {
                auto& style=home::Data().cosmetic;
                style=(style+(prev?3:1))%4;
                home::Dirty();
                page.error=0;
            }
            return;
        default:return;
    }
    page.error=home::StorePersonal(seat,options)?0:150;
}
template<class Bar,class Text> void Draw(const Page& page,yyc::CInstance*,int owner,
                                        double,double,double,int tint,Bar bar,Text text) {
    const int seat=party::Owner(owner);
    if(!party::Valid(seat)) return;
    const auto& c=home::Config();
    const auto& opt=c.personal[seat-1];
    const int white=gui::kWhite,gold=gui::Rgb(255,230,151);
    const char* labels[]={"panel size","vibration","goals","job alerts","decoration"};
    const char* styles[]={"none","crown","halo","sparks"};
    const int style=seat==1?0:home::Data().cosmetic;
    const char* values[]={opt.compact?"compact":"large",
        opt.vibration==2?"full":opt.vibration==1?"light":"off",
        opt.goals?"on":"quiet",opt.production?"on":"manual",styles[style>=0 && style<=3?style:0]};
    const char* hints[]={"compact shows more world",c.rumble?"for your controller":"team vibration is off",
                         "craft and build tracker","when a station is free","for this world only"};
    text(18,27,"p"+std::to_string(seat)+" options",.89,tint);
    text(408,27,"b back",.76,white,gui::kAlignRight);
    bar(49,2,gui::Rgb(46,66,92));
    for(int i=0;i<(seat==1?4:5);++i) {
        const int cy=seat==1?87+49*i:77+42*i;
        if(page.row==i) bar(cy-18,37,gui::Rgb(37,76,101));
        text(24,cy,labels[i],.8,page.row==i?tint:white);
        text(402,cy,values[i],.82,page.row==i?gold:white,gui::kAlignRight);
    }
    text(18,290,page.error?"settings write failed":hints[page.row],.74,page.error?gold:white);
    bar(324,2,gui::Rgb(46,66,92));
    text(18,352,"left/right or a   change",.72,tint);
    text(18,387,"saved for this player",.72,white);
}
}
#endif

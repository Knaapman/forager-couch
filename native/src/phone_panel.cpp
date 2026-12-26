#include "phone_transport.h"
#include "gui.h"
#include "couch_items.h"
#include "party_seats.h"
#include "log.h"
#include <algorithm>
#include <cmath>

namespace coop::phone {
namespace {
using yyc::CInstance;
using gui::Rgb;
constexpr int ink=Rgb(24,18,40), paper=Rgb(255,251,240), aqua=Rgb(120,248,255);
constexpr int gold=Rgb(255,233,54), sun=Rgb(255,255,177), shadow=Rgb(246,131,27);
constexpr int background=Rgb(45,40,67), card=Rgb(67,61,89), tile=Rgb(91,87,111);
constexpr int muted=Rgb(200,195,225);

void Box(double x,double y,double w,double h,int color) {
    gui::Fill({x,y,x+w-1,y+h-1},color);
}
void Label(double x,double y,const std::string& value,double size,int color=paper,
           int align=gui::kAlignLeft,double span=330) {
    if(value.empty()) return;
    gui::Text(x,y,value,(std::min)(size,span/(15.*value.size())),color,align);
}

void Picture(CInstance* world,const Row& row,double x,double y,double size) {
    if(row.icon>=0) couch_items::DrawIcon(world,row.icon,x,y,size);
    else if(row.sprite>=0 && row.w>0 && row.h>0) {
        const double s=size/(std::max)(row.w,row.h);
        gui::SpritePart(row.sprite,row.sub,0,0,row.w,row.h,x-row.w*s*.5,y-row.h*s*.5,s,s);
    } else Label(x,y,row.badge.empty()?row.name:row.badge,1.05,paper,gui::kAlignCenter,size);
}
std::vector<std::string> Wrap(const std::string& value) {
    std::vector<std::string> lines;
    std::istringstream input(value); std::string line;
    while(std::getline(input,line)) {
        while(line.size()>28) {
            const size_t split=line.rfind(' ',28);
            if(split==std::string::npos || split==0) break;
            lines.push_back(line.substr(0,split));line.erase(0,split+1);
        }
        if(!line.empty()) lines.push_back(line);
    }
    return lines;
}
void Meter(double x,double y,int amount,int color) {
    Box(x,y,309,14,ink);
    const int fill=std::clamp(amount,0,100)*305/100;
    if(fill) Box(x+2,y+2,fill,10,color);
}
void Details(CInstance* world,const Row& row) {
    Box(552,79,80,80,background);
    Picture(world,row,592,119,68);
    Label(648,99,row.name,1.04,paper,gui::kAlignLeft,214);
    Label(648,139,row.subtitle,.88,gold,gui::kAlignLeft,214);
    Box(552,172,309,2,muted);
    if(!row.parts.empty()) {
        const int n=int(row.parts.size());
        const int cols=n>5?2:1,lines=(std::min)(6,(n+cols-1)/cols);
        const double cell=310./cols,step=(std::min)(36.,148./lines);
        for(int i=0;i<n && i<12;i++) {
            const auto& p=row.parts[i];
            const double x=552+cell*(i/lines),y=180+(i%lines+.5)*step;
            const auto counts=std::to_string(p.have)+"/"+std::to_string(p.need);
            couch_items::DrawIcon(world,p.id,x+14,y,(std::min)(28.,step-2));
            if(cols==1) Label(x+34,y,p.name,.83,paper,gui::kAlignLeft,156);
            Label(x+cell-4,y,counts,.86,p.have<p.need?Rgb(255,169,164):aqua,gui::kAlignRight,108);
        }
    } else {
        const auto lines=Wrap(row.description);
        const size_t count=(std::min)(size_t(9),lines.size());
        const double height=row.progress<0?148.:121.;
        const double step=(std::min)(27.,height/(std::max)(size_t(1),count));
        if(row.stamina>=0 && count==2) {
            Label(553,197,lines[0],.89,paper,gui::kAlignLeft,305);
            Meter(552,217,row.progress,Rgb(255,106,119));
            Label(553,260,lines[1],.89,paper,gui::kAlignLeft,305);
            Meter(552,280,row.stamina,aqua);
        } else {
            for(size_t i=0;i<count;++i)
                Label(553,183+step*(i+.5),lines[i],(std::min)(.86,step/25.),paper,gui::kAlignLeft,305);
            if(row.progress>=0) Meter(552,307,row.progress,row.progress>=100?aqua:gold);
        }
    }
    if(!row.footer.empty()) {
        Box(552,333,309,2,muted);
        Label(553,356,row.parts.size()>12?"tap for details":row.footer,.87,gold,gui::kAlignLeft,305);
    }
}
void Paint(CInstance* world,const Request& data,const Query& q,int seat) {
    const auto& page=data.pages[seat];
    const int first=q.page*perPage;
    const int pages=(std::max)(1,(page.total+perPage-1)/perPage);
    const Row* chosen=nullptr;
    yyc::CallReal(world,"draw_clear_alpha",{double(background),1});
    Box(0,0,width,52,ink);
    Box(0,50,width,2,gold);
    Label(25,26,"p"+std::to_string(seat),1.10,page.tint?page.tint:paper);
    Label(89,26,page.title,1.14,paper,gui::kAlignLeft,280);
    if(q.menu==Bag) Label(517,26,std::to_string(page.total)+" stacks",.84,muted,gui::kAlignRight,145);
    Label(875,26,page.caption,.86,aqua,gui::kAlignRight);
    for(int index=0;index<int(page.rows.size());index++) {
        const auto& it=page.rows[index];
        const double left=24+100*(index%5),top=62+100*(index/5);
        const bool active=(q.menu==Bag?it.icon:first+index)==q.item || (q.item<0 && index==0);
        if(active) chosen=&it;
        Box(left,top,92,92,ink);
        Box(left+3,top+3,86,86,active?gold:gui::Rgb(106,99,131));
        Box(left+3,top+3,86,4,active?sun:gui::Rgb(143,135,166));
        Box(left+3,top+85,86,4,active?shadow:card);
        Box(left+7,top+7,78,78,ink);
        const bool hasIcon=it.icon>=0 || (it.sprite>=0 && it.w>0 && it.h>0);
        const bool badge=hasIcon && !it.badge.empty();
        Box(left+10,top+10,72,72,active && hasIcon?gold:tile);
        Picture(world,it,left+46,top+(badge?35:46),badge?48:60);
        if(badge) {
            Box(left+10,top+60,72,22,ink);
            const int tint=it.badge=="need"?Rgb(255,169,164):
                it.badge=="ready"?aqua:it.badge=="view"?muted:paper;
            Label(left+46,top+71,it.badge,.84,tint,gui::kAlignCenter,68);
        }
        if(active) for(int x:{0,1}) for(int y:{0,1}) {
            Box(left+(x?77:-3),top+(y?90:-3),18,5,paper);
            Box(left+(x?90:-3),top+(y?77:-3),5,18,paper);
        }
    }
    Box(534,62,346,322,ink);
    Box(537,65,340,316,card);
    if(chosen) Details(world,*chosen);
    else {
        Label(266,213,page.empty,.95,muted,gui::kAlignCenter,440);
        Label(708,217,"no selection",.9,muted,gui::kAlignCenter);
    }
    Label(28,379,"swipe",.86,pages>1?aqua:muted);
    Label(270,379,std::to_string(q.page+1)+(q.menu==Goals?"":" / "+std::to_string(pages)),.95,paper,gui::kAlignCenter,170);
    Label(510,379,"page",.86,muted,gui::kAlignRight);
    // Opposite corners check orientation and channel order on this runtime.
    // The pair of swatches also rejects blank buffers or an incorrect viewport.
    Box(0,0,5,5,Rgb(225,85,40));
    Box(width-5,height-5,5,5,Rgb(32,134,215));
}

// Use one draw target at a time, never an application surface or framebuffer.
// A short-lived target avoids reusing IDs across room changes and GPU resets.
struct Target {
    CInstance* world;
    int surface=-1, buffer=-1;
    bool bound=false;
    void reset() {
        if(bound) {yyc::CallReal(world,"surface_reset_target",{});bound=false;}
    }
    ~Target() {
        reset();
        if(buffer>=0) yyc::CallReal(world,"buffer_delete",{double(buffer)});
        if(surface>=0) yyc::CallReal(world,"surface_free",{double(surface)});
    }
};
bool Supported() {
    for(const char* name:{"surface_create","surface_free","surface_exists","surface_set_target",
          "surface_reset_target","surface_get_target","draw_clear_alpha","buffer_create","buffer_get_surface",
          "buffer_get_address","buffer_get_size","buffer_delete"})
        if(!yyc::BuiltinAddress(name)) {Log("phone: missing %s",name);return false;}
    return true;
}
bool ReadPixels(CInstance* world,int buffer,Output& out) {
    yyc::RValue address{},arg=yyc::Real(double(buffer));
    yyc::CallBuiltin("buffer_get_address",world,1,&arg,&address);
    const auto* raw=(address.kind&yyc::kKindMask)==yyc::kPtr?
        static_cast<const unsigned char*>(address.ptr):nullptr;
    yyc::Free(&address);
    if(!raw) {Log("phone: runtime has no readable panel buffer");return false;}
    const size_t stride=width*4;
    auto match=[](const unsigned char* sample,int r,int g,int b) {
        return abs(sample[0]-r)<=2 && abs(sample[1]-g)<=2 && abs(sample[2]-b)<=2;
    };
    for(int flip:{0,1}) for(int swap:{0,1}) {
        auto row=[&](int y){return raw+(flip?height-y-1:y)*stride;};
        if(!match(row(1)+4,swap?40:225,85,swap?225:40) ||
           !match(row(height-2)+(width-2)*4,swap?215:32,134,swap?32:215)) continue;
        out.pixels.resize(bytes);
        for(int y=0;y<height;y++) {
            const auto* src=row(y);
            auto* dst=out.pixels.data()+y*stride;
            for(int x=0;x<width;x++,src+=4,dst+=4) {
                dst[0]=src[swap?2:0];dst[1]=src[1];dst[2]=src[swap?0:2];dst[3]=255;
            }
        }
        // Hide the calibration marks using the adjacent background pixels.
        for(int i=0;i<5;i++) {
            auto* top=out.pixels.data()+stride*i;
            auto* bottom=out.pixels.data()+stride*(height-1-i);
            for(int j=0;j<5;j++) {
                std::copy_n(top+5*4,4,top+j*4);
                std::copy_n(bottom+(width-6)*4,4,bottom+(width-1-j)*4);
            }
        }
        return true;
    }
    Log("phone: calibration failed (%d %d %d at first pixel)",raw[0],raw[1],raw[2]);
    return false;
}
bool Render(CInstance* world,const Request& data,const Query& q,int seat,Output& out) {
    using yyc::CallReal;
    static const bool available=Supported();
    if(!available || gui::PanelTransform::current) return false;
    Target t{world};
    const double prior=CallReal(world,"surface_get_target",{});
    const double surface=CallReal(world,"surface_create",{width,height});
    if(!std::isfinite(surface) || surface<0 || surface>INT_MAX || surface!=std::floor(surface) ||
       surface==prior || !CallReal(world,"surface_exists",{surface})) return false;
    t.surface=int(surface);
    const double ok=CallReal(world,"surface_set_target",{surface});
    t.bound=CallReal(world,"surface_get_target",{})==surface;
    if(!t.bound) {
        // Some runner versions signal success only in the return value.
        if(ok>0) t.bound=true;
        Log("phone: target unavailable, result %.0f",ok);
        return false;
    }
    Paint(world,data,q,seat);
    t.reset();
    if(CallReal(world,"surface_get_target",{})!=prior) return false;
    // GameMaker Studio 2.2 uses five parameters, one-byte alignment, copy mode.
    const double buffer=CallReal(world,"buffer_create",{double(bytes),1,1});
    if(!std::isfinite(buffer) || buffer<0 || buffer>INT_MAX || buffer!=std::floor(buffer)) return false;
    t.buffer=int(buffer);
    if(CallReal(world,"buffer_get_size",{buffer})!=bytes) return false;
    CallReal(world,"buffer_get_surface",{buffer,surface,0,0,0});
    return ReadPixels(world,t.buffer,out);
}
struct Cache {
    Query q{};
    Page page;
    ULONGLONG updated=0,painted=0;
};
} // namespace

void Draw(CInstance* world) noexcept {
    static Cache cache[5];
    static ULONGLONG next=0;
    static int last=0;
    const auto now=GetTickCount64();
    if(!world || now>=permission || now<next) return;
    const auto data=std::atomic_load(&requested);
    if(!data || data->epoch!=epoch.load()) return;
    try {
        for(int offset=1;offset<=4;offset++) {
            const int seat=(last+offset-1)%4+1;
            const auto& q=data->seats[seat];
            if(q.until<=now || !party::Joined(seat) || q.generation!=party::roster[seat].generation ||
                std::atomic_load(&ready[seat])) continue;
            const auto& page=data->pages[seat];
            if(q.page && page.rows.empty()) continue;
            if(q.item!=-1) {
                if(q.menu==Bag) {
                    if(std::none_of(page.rows.begin(),page.rows.end(),[&](const Row& row){return row.icon==q.item;})) continue;
                } else if(q.item<q.page*perPage || q.item>=q.page*perPage+int(page.rows.size())) continue;
            }
            auto& prev=cache[seat];
            const bool invalidated=refresh[seat].exchange(false);
            const bool redraw=invalidated || !prev.q.same(q) || !prev.painted ||
                              !(prev.page==page) || now>prev.painted+15000;
            if(!redraw && now<prev.updated+550) continue;
            auto out=std::make_shared<Output>();
            out->source=data;
            out->header={0x50434f55u,q.generation,unsigned(q.page),unsigned(q.item),width,height,unsigned(seat),q.tag};
            out->created=now;
            next=now+35;
            last=seat;
            if(redraw) {
                if(!Render(world,*data,q,seat,*out)) {
                    next=now+2500;
                    Log("phone: renderer unavailable, retaining phone layout");
                    return;
                }
                prev.q=q;prev.page=page;prev.painted=now;
#ifdef COUCH_INPUT_TEST
                Log("phone: rendered p%d page %d item %d in %llu ms",seat,q.page,q.item,GetTickCount64()-now);
#endif
            }
            prev.updated=now;
            std::atomic_store(&ready[seat],std::move(out));
            return;
        }
    } catch(...) {next=now+2500;}
}
} // namespace coop::phone

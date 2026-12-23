// Immediate-mode drawing and input on top of GML builtins, in GUI coordinates. Game thread only:
// drawing calls belong in a Draw GUI event, input queries in a Step event.
#pragma once

#include <initializer_list>
#include <string>

#include "yyc.h"

namespace coop::gui {

constexpr int kAlignLeft = 0;
constexpr int kAlignCenter = 1;
constexpr int kAlignRight = 2;

constexpr int Rgb(int r, int g, int b) { return r | (g << 8) | (b << 16); }  // GML colours are BGR
inline constexpr int seatColors[] = {
    Rgb(255,244,206),Rgb(113,233,251),Rgb(255,169,196),
    Rgb(151,245,156),Rgb(255,202,99),Rgb(206,171,255),
    // P3 raspberry and P4 tangerine. Keep a low channel so bright
    // scenes don't bleach the white player sprites and small HUD labels.
    Rgb(255,70,199),Rgb(255,120,32)
};
inline constexpr int SeatColor(int index) {
    constexpr int count=sizeof(seatColors)/sizeof(*seatColors);
    return seatColors[index>=0 && index<count?index:0];
}

struct Rect {
    double x1, y1, x2, y2;
    bool Contains(double x, double y) const { return x >= x1 && x <= x2 && y >= y1 && y <= y2; }
};

#ifdef COUCH_FOUR
// Existing personal menus lay out on a 1000 x 660 GUI. Project all their
// columns with extra room for readable square pixels on short split panes.
// Restore the real GUI on scope exit.
struct PanelTransform {
    double x,y,scale,columns;
    int seat;
    inline static thread_local const PanelTransform* current=nullptr;
    const PanelTransform* prior=current;
    PanelTransform(double l,double t,double s,double across,int player)
        :x(l),y(t),scale(s),columns(across),seat(player){current=this;}
    ~PanelTransform(){current=prior;}
    PanelTransform(const PanelTransform&)=delete;
    PanelTransform& operator=(const PanelTransform&)=delete;
    Rect Map(Rect r) const {return {x+columns*r.x1,y+scale*r.y1,x+columns*r.x2,y+scale*r.y2};}
};
inline std::string SeatText(std::string text,int seat) {
    if(seat<=2) return text;
    for(size_t i=0;i+1<text.size();++i)
        if((text[i]=='p' || text[i]=='P') && text[i+1]=='2' &&
           // P1/P2 names the two actual full-menu controllers.
           !(i>=3 && text.compare(i-3,3,"p1/")==0) &&
           (i==0 || text[i-1]<'a' || text[i-1]>'z') &&
           (i+2>=text.size() || text[i+2]<'0' || text[i+2]>'9')) text[i+1]=char('0'+seat);
    return text;
}
#endif

// Every call needs an instance to run in; set it at the start of each event.
void Begin(yyc::CInstance* self);

// Only the current Draw GUI pass may suppress contextual world prompts.
// In particular, do not mark a confirmation as seen behind native dialogue.
class ContextHints {
    inline static bool allowed=true;
    bool previous;
public:
    explicit ContextHints(bool show):previous(allowed) { allowed=previous && show; }
    ContextHints(const ContextHints&)=delete;
    ContextHints& operator=(const ContextHints&)=delete;
    ~ContextHints() { allowed=previous; }
    static bool Allowed() { return allowed; }
};
inline bool ContextHintsAllowed() { return ContextHints::Allowed(); }

double Call(const char* builtin, std::initializer_list<double> args);
double GuiWidth();
double GuiHeight();
double MouseX();
double MouseY();
bool MousePressed();              // left button went down this step
bool KeyPressed(int virtualKey);  // e.g. VK_ESCAPE, VK_RETURN, VK_BACK

constexpr int kWhite = Rgb(255, 255, 255);

void Fill(const Rect& r, int color, double alpha = 1.0);
// Part of a sprite's frame (sprite pixels from `left`, `top`, `w` x `h`) drawn at (x, y), scaled; `blend` tints it.
void SpritePart(int sprite, int frame, double left, double top, double w, double h, double x, double y,
                double xscale, double yscale, int blend = kWhite);
// A sprite's frame stretched over `r` with its corners (`corner` sprite pixels) kept whole at `scale`: the game's
// boxes (sprTextBox) at any size.
void Box9(int sprite, int frame, const Rect& r, double corner, double scale, int blend = kWhite);
// Forager's nine-slice has a translucent center. Dim the scene only
// inside the border so bright pickups cannot wash out controller text.
inline void PersonalPanel(const Rect& r,double scale) {
    const double inset=5*scale;
    Fill({r.x1+inset,r.y1+inset,r.x2-inset,r.y2-inset},Rgb(19,31,54),.78);
    Box9(1266,5,r,8,1.5*scale);
}
// A sprite's frame stretched sideways over `r`, scaled to r's height, with its ends (`cap` sprite pixels) kept
// whole: a button body at any width.
void Bar3(int sprite, int frame, const Rect& r, double cap, int blend = kWhite);
void Frame(const Rect& r, int color, double alpha = 1.0);
// Text in the game's font (always shown in capitals); (x, y) is the anchor for `align`, vertically centred.
void Text(double x, double y, const std::string& text, double scale, int color, int align = kAlignLeft);
// Restores the draw state the game expects (font, colour, alignment).
void End();

// keyboard_string: the text typed since it was last reset.
std::string TypedText();
void SetTypedText(const std::string& text);

}  // namespace coop::gui

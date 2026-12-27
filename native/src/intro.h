#pragma once
namespace coop {
bool IntroInstall();
void EndIntro();
}
#ifdef COUCH_INPUT_TEST
#include <atomic>
namespace coop {
namespace lab {
// Only the picker advances frames. Only a final runner GetState can
// acknowledge a button. Capability queries never count as a press.
struct ControllerChoice {
    enum Phase { Waiting, Neutral, Right, Released, Done };
    std::atomic<Phase> phase{Waiting};
    std::atomic<unsigned> frame{0};
    static constexpr unsigned right=8,confirm=4096;
    void Stop(){phase=Done;}
    void Next(bool focused){
        if(!focused || phase==Done || ++frame>74) Stop();
    }
    void Observe(unsigned device,bool neutral){
        if(device || !frame.load()) return;
        if(!neutral){Stop();return;}
        Phase expected=Waiting;
        phase.compare_exchange_strong(expected,Neutral);
    }
    unsigned Runner(unsigned device,bool ready,unsigned short& buttons,unsigned long& packet){
        const unsigned f=frame.load();
        if(device || !f || phase==Done) return 0;
        if(!ready || buttons){Stop();return 0;}
        if(f>=31 && f<=41){
            Phase expected=Neutral;
            phase.compare_exchange_strong(expected,Right);
            if(phase==Right) buttons=right;
        } else if(f>=42 && f<65){
            Phase expected=Right;
            phase.compare_exchange_strong(expected,Released);
        } else if(f>=65 && f<=74){
            Phase expected=Released;
            // Deliver exactly one A. The picker may disappear immediately,
            // without a subsequent frame on which to clear a held button.
            if(phase.compare_exchange_strong(expected,Done)) buttons=confirm;
        }
        packet+=buttons;
        return buttons;
    }
};
inline ControllerChoice choice{};
inline void EndSelection(){choice.Stop();}
}
}
#endif

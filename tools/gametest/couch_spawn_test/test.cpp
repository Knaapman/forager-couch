#include "couch_spawn.h"

#include <cstdio>
#include <limits>

using namespace coop::couch_spawn;
#define CHECK(x) do { if(!(x)) { std::printf("FAIL line %d: %s\n",__LINE__,#x); return 1; } } while(0)

static Plan Rates(int percent=50,int gap=1) {
    Plan p{};
    p.extraPercent.fill(percent);
    p.minimumGapSteps=gap;
    return p;
}

static Sample Normal(std::uint64_t serial, Kind kind=Kind::Berry) {
    return {1,serial,serial,true,Source::Natural,kind,true,6,10};
}

int main() {
    Scheduler q;
    CHECK(q.Observe(Normal(1))==Result::Ignore);
    CHECK(!q.Start(0,Rates()));
    CHECK(!q.Start(1,Plan{}));
    CHECK(!q.Start(1,Rates(0)));
    CHECK(!q.Start(1,Rates(10,0)));
    CHECK(q.Start(1,Rates()));
    auto invalid=Rates();
    invalid.extraPercent[5]=51;
    CHECK(!q.Start(1,invalid));
    CHECK(q.Observe(Normal(1))==Result::Ignore);
    CHECK(!q.Start(1,Rates(-1)));
    std::puts("PASS opt in only, invalid settings disarm the old plan");

    for(int pct=1;pct<=50;++pct) {
        CHECK(q.Start(1,Rates(pct)));
        int requests=0;
        for(int i=1;i<=2000;++i) {
            const auto outcome=q.Observe(Normal(i));
            CHECK(outcome==Result::Count || outcome==Result::WouldRequest);
            if(outcome==Result::WouldRequest) ++requests;
            CHECK(requests==pct*i/100);
        }
    }
    std::puts("PASS exact cumulative request ceiling at all supported percentages across 100000 samples");

    Plan mixed{{0,25,40,15,0,20},1};
    CHECK(q.Start(1,mixed));
    unsigned serial=0;
    for(int i=1;i<=100;++i) {
        for(std::size_t k=0;k<kKinds;++k) {
            const int p=mixed.extraPercent[k];
            const Result expected=p==0?Result::Ignore:
                i*p/100>(i-1)*p/100?Result::WouldRequest:Result::Count;
            CHECK(q.Observe(Normal(++serial,static_cast<Kind>(k)))==expected);
        }
    }
    CHECK(q.Observe(Normal(++serial,Kind::Unknown))==Result::Ignore);
    CHECK(q.Observe(Normal(++serial,static_cast<Kind>(-1)))==Result::Ignore);
    std::puts("PASS category isolation, disabled categories and unknown classifications");

    CHECK(q.Start(1,Rates()));
    serial=0;
    for(auto src:{Source::Unknown,Source::Load,Source::Generation,Source::Scripted,Source::Bonus}) {
        auto event=Normal(++serial);
        event.source=src;
        CHECK(q.Observe(event)==Result::Ignore);
        CHECK(q.Observe(Normal(serial))==Result::Ignore);
    }
    auto failed=Normal(++serial);
    failed.created=false;
    CHECK(q.Observe(failed)==Result::Ignore);
    auto nested=Normal(++serial);
    nested.source=Source::Nested;
    CHECK(q.Observe(nested)==Result::Ignore);
    CHECK(q.Observe(Normal(serial))==Result::Count);
    CHECK(q.Observe(Normal(serial))==Result::Ignore);
    CHECK(q.Observe(Normal(++serial))==Result::WouldRequest);
    std::puts("PASS failed, restored, scripted and generated events do not count, nested calls cannot double count");

    serial=0;
    CHECK(q.Start(1,Rates()));
    for(int population:{-1,0,10,11}) {
        CHECK(q.Observe(Normal(++serial))==Result::Count);
        auto full=Normal(++serial);
        full.population=population;
        CHECK(q.Observe(full)==Result::AtCapacity);
    }
    auto missing=Normal(++serial);
    missing.limit=-1;
    CHECK(q.Observe(missing)==Result::AtCapacity);
    CHECK(q.Observe(Normal(++serial))==Result::Count);
    std::puts("PASS full or missing population and limits discard credit");

    CHECK(q.Start(1,Rates(50,5)));
    CHECK(q.Observe(Normal(1))==Result::Count);
    CHECK(q.Observe(Normal(2))==Result::WouldRequest);
    CHECK(q.Observe(Normal(3,Kind::Enemy))==Result::Count);
    CHECK(q.Observe(Normal(4,Kind::Enemy))==Result::Throttled);
    CHECK(q.Observe(Normal(7,Kind::Enemy))==Result::Count);
    auto sameStep=Normal(8,Kind::Enemy);
    sameStep.step=7;
    CHECK(q.Observe(sameStep)==Result::WouldRequest);
    sameStep.kind=Kind::Rock;
    ++sameStep.serial;
    CHECK(q.Observe(sameStep)==Result::Count);
    ++sameStep.serial;
    CHECK(q.Observe(sameStep)==Result::Throttled);
    std::puts("PASS one shared gap across categories, no same-step burst or queued catch-up");

    CHECK(q.Start(1,Rates()));
    CHECK(q.Observe(Normal(1))==Result::Count);
    auto solo=Normal(2);
    solo.partyReady=false;
    CHECK(q.Observe(solo)==Result::Ignore);
    CHECK(q.Observe(Normal(3))==Result::Ignore);
    CHECK(q.Start(2,Rates()));
    CHECK(q.Observe(Normal(4))==Result::Ignore);
    auto next=Normal(1);
    next.epoch=2;
    CHECK(q.Observe(next)==Result::Count);
    q.Stop();
    ++next.serial;
    CHECK(q.Observe(next)==Result::Ignore);
    std::puts("PASS teardown, solo and epoch changes isolate parties and clear credit");

    CHECK(q.Start(1,Rates(50,2)));
    CHECK(q.Observe(Normal(0))==Result::Ignore);
    auto last=Normal(100);
    last.step=(std::numeric_limits<std::uint64_t>::max)()-1;
    CHECK(q.Observe(last)==Result::Count);
    CHECK(q.Observe(Normal(101))==Result::Ignore);
    last.serial=102;
    CHECK(q.Observe(last)==Result::WouldRequest);
    CHECK(q.Observe(Normal(99))==Result::Ignore);
    ++last.step;
    ++last.serial;
    CHECK(q.Observe(last)==Result::Count);
    ++last.serial;
    CHECK(q.Observe(last)==Result::Throttled);
    std::puts("PASS stale ticks and serials rejected, minimum spacing survives near the tick limit");
    return 0;
}

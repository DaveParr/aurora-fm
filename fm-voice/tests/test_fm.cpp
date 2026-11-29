#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "../fm.h"
#include <cmath>

static const float kSr = 48000.f;

TEST_CASE("midiToHz - A4 and octaves")
{
    CHECK(fm::midiToHz(69.f) == doctest::Approx(440.f));
    CHECK(fm::midiToHz(81.f) == doctest::Approx(880.f));
    CHECK(fm::midiToHz(57.f) == doctest::Approx(220.f));
}

TEST_CASE("quantiseRatio - endpoints and clamping")
{
    CHECK(fm::quantiseRatio(0.f) == 0.5f);
    CHECK(fm::quantiseRatio(1.f) == 8.f);
    CHECK(fm::quantiseRatio(-1.f) == 0.5f);
    CHECK(fm::quantiseRatio(2.f) == 8.f);
}

TEST_CASE("decaySeconds - range")
{
    CHECK(fm::decaySeconds(0.f) == doctest::Approx(0.02f));
    CHECK(fm::decaySeconds(1.f) == doctest::Approx(5.f).epsilon(0.01));
}

TEST_CASE("Envelope - silent until triggered, then decays")
{
    fm::Envelope e;
    e.Init(kSr);
    e.SetDecay(0.1f);
    for(int i = 0; i < 100; i++)
        CHECK(e.Process() == 0.f);
    e.Trigger();
    float peak = 0.f;
    for(int i = 0; i < 100; i++)
        peak = std::fmax(peak, e.Process());
    CHECK(peak == doctest::Approx(1.f));
    for(int i = 0; i < static_cast<int>(kSr); i++)
        e.Process();
    CHECK(e.Level() == 0.f);
}

TEST_CASE("Envelope - hold sustains at full level")
{
    fm::Envelope e;
    e.Init(kSr);
    e.SetDecay(0.05f);
    e.SetHold(true);
    for(int i = 0; i < static_cast<int>(kSr); i++)
        e.Process();
    CHECK(e.Level() == doctest::Approx(1.f));
    e.SetHold(false);
    for(int i = 0; i < static_cast<int>(kSr); i++)
        e.Process();
    CHECK(e.Level() == 0.f);
}

TEST_CASE("Voice - silent before trigger")
{
    fm::Voice v;
    v.Init(kSr);
    v.SetLevel(1.f);
    for(int i = 0; i < 1000; i++)
        CHECK(v.Process() == 0.f);
}

TEST_CASE("Voice - output bounded and non-silent after trigger")
{
    fm::Voice v;
    v.Init(kSr);
    v.SetFreq(220.f);
    v.SetRatio(2.f);
    v.SetIndex(10.f);
    v.SetFeedback(0.6f);
    v.SetLevel(1.f);
    v.SetDecay(1.f);
    v.Trigger();
    float peak = 0.f;
    for(int i = 0; i < 48000; i++)
    {
        float s = v.Process();
        CHECK(std::isfinite(s));
        peak = std::fmax(peak, std::fabs(s));
    }
    CHECK(peak > 0.3f);
    CHECK(peak <= 1.0001f);
}

TEST_CASE("Voice - zero index gives a pure sine at the set frequency")
{
    fm::Voice v;
    v.Init(kSr);
    v.SetFreq(480.f); // 480 Hz
    v.SetRatio(1.f);
    v.SetIndex(0.f);
    v.SetLevel(1.f);
    v.SetDecay(5.f);
    v.SetHold(true);
    for(int i = 0; i < 48000; i++) // let smoothing and attack settle
        v.Process();
    int crossings = 0;
    float prev = v.Process();
    for(int i = 0; i < 4800; i++) // 48 cycles
    {
        float s = v.Process();
        if(prev < 0.f && s >= 0.f)
            crossings++;
        prev = s;
    }
    CHECK(crossings >= 47);
    CHECK(crossings <= 49);
}

TEST_CASE("Voice - index adds harmonics (more zero crossings than a sine)")
{
    auto crossings = [](float index) {
        fm::Voice v;
        v.Init(kSr);
        v.SetFreq(200.f);
        v.SetRatio(3.f);
        v.SetIndex(index);
        v.SetLevel(1.f);
        v.SetDecay(5.f);
        v.SetHold(true);
        for(int i = 0; i < 48000; i++)
            v.Process();
        int   n    = 0;
        float prev = v.Process();
        for(int i = 0; i < 48000; i++)
        {
            float s = v.Process();
            if(prev < 0.f && s >= 0.f)
                n++;
            prev = s;
        }
        return n;
    };
    CHECK(crossings(8.f) > crossings(0.f));
}

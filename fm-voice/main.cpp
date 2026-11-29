/** fm-voice
 *
 *  A simple two-operator FM voice for the Qu-Bit Aurora.
 *
 *  Pitch is the WARP knob (coarse, C1..C5) plus 1V/oct on the WARP CV input.
 *  Trigger a note with the FREEZE gate input or button; hold the REVERSE
 *  gate input or button to sustain (drone).
 *
 *    TIME        modulator ratio (0.5 .. 8, stepped)
 *    REFLECT     FM index (brightness)
 *    BLUR        modulator feedback (adds grit)
 *    ATMOSPHERE  decay time (20 ms .. 5 s)
 *    MIX         output level
 *    WARP        pitch
 *
 *  CV inputs add to the TIME, REFLECT, BLUR and ATMOSPHERE knobs, and MIX CV
 *  adds to output level. Output is mono on both channels.
 */
#include "aurora.h"
#include "colour.h"
#include "fm.h"

using namespace daisy;
using namespace aurora;

Hardware    hw;
fm::Voice   voice;
volatile float g_env = 0.f;

static float clamp01(float x) { return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); }

/** Knob plus CV, both normalised 0..1. */
static float knobCv(int knob, int cv)
{
    return clamp01(hw.GetKnobValue(knob) + hw.GetCvValue(cv));
}

void AudioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size)
{
    hw.ProcessAllControls();

    /** 48 + 0..48 semitones = C3..C7 base, plus +-60 semitones of V/Oct. */
    float note = 24.f + 48.f * hw.GetKnobValue(KNOB_WARP) + hw.GetWarpVoct();
    voice.SetFreq(fm::midiToHz(note));
    voice.SetRatio(fm::quantiseRatio(knobCv(KNOB_TIME, CV_TIME)));
    voice.SetIndex(10.f * knobCv(KNOB_REFLECT, CV_REFLECT));
    voice.SetFeedback(0.6f * knobCv(KNOB_BLUR, CV_BLUR));
    voice.SetDecay(fm::decaySeconds(knobCv(KNOB_ATMOSPHERE, CV_ATMOSPHERE)));
    voice.SetLevel(knobCv(KNOB_MIX, CV_MIX));

    if(hw.GetGateTrig(GATE_FREEZE) || hw.GetButton(SW_FREEZE).RisingEdge())
        voice.Trigger();
    voice.SetHold(hw.GetGateState(GATE_REVERSE) || hw.GetButton(SW_REVERSE).Pressed());

    for(size_t i = 0; i < size; i++)
    {
        float s   = voice.Process();
        out[0][i] = s;
        out[1][i] = s;
    }
    g_env = voice.EnvLevel();
}

int main(void)
{
    hw.Init();
    voice.Init(hw.AudioSampleRate());
    hw.StartAudio(AudioCallback);

    const Leds knobLeds[KNOB_LAST] = {
        LED_1,  // KNOB_TIME
        LED_2,  // KNOB_REFLECT
        LED_3,  // KNOB_MIX
        LED_4,  // KNOB_ATMOSPHERE
        LED_5,  // KNOB_BLUR
        LED_6,  // KNOB_WARP
    };

    while(1)
    {
        hw.ClearLeds();
        for(int i = 0; i < KNOB_LAST; i++)
        {
            Rgb c = hsvToRgb(hw.GetKnobValue(i), 1.f, 0.4f);
            hw.SetLed(knobLeds[i], c.r, c.g, c.b);
        }
        /** FREEZE LED follows the envelope; bottom LEDs glow with it too. */
        float e = g_env;
        hw.SetLed(LED_FREEZE, e, e, e);
        hw.SetLed(LED_BOT_1, 0.f, 0.f, e);
        hw.SetLed(LED_BOT_2, 0.f, 0.f, e);
        hw.SetLed(LED_BOT_3, 0.f, 0.f, e);
        hw.WriteLeds();
    }
}

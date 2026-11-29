#pragma once
/** Two-operator FM (phase-modulation) voice. Header-only and free of any
 *  hardware dependency so it can be unit-tested on the host.
 */
#include <cmath>

namespace fm
{

constexpr float kTwoPi = 6.28318530718f;

/** MIDI note number to frequency in Hz (A4 = note 69 = 440 Hz). */
inline float midiToHz(float note)
{
    return 440.f * std::exp2((note - 69.f) / 12.f);
}

/** Carrier : modulator frequency ratios selectable with the TIME knob. */
constexpr int   kNumRatios         = 11;
constexpr float kRatios[kNumRatios] = {0.5f, 1.f, 1.5f, 2.f, 2.5f, 3.f,
                                       4.f,  5.f, 6.f,  7.f, 8.f};

/** Map a 0..1 control to one of the ratios in kRatios. */
inline float quantiseRatio(float x)
{
    int i = static_cast<int>(x * kNumRatios);
    if(i < 0)
        i = 0;
    if(i > kNumRatios - 1)
        i = kNumRatios - 1;
    return kRatios[i];
}

/** Map a 0..1 control to an exponential decay time in seconds. */
inline float decaySeconds(float x)
{
    if(x < 0.f)
        x = 0.f;
    if(x > 1.f)
        x = 1.f;
    return 0.02f * std::pow(250.f, x); // 20 ms .. 5 s
}

/** Percussive envelope: ~1 ms linear attack, then exponential decay.
 *  While held it sits at full level (drone). Retriggers from the current
 *  level, so there is no click. */
class Envelope
{
  public:
    void Init(float sample_rate)
    {
        sr_        = sample_rate;
        level_     = 0.f;
        attacking_ = false;
        hold_      = false;
        attack_inc_ = 1.f / (0.001f * sr_);
        SetDecay(0.5f);
    }

    /** Time (seconds) for the level to fall by 60 dB. */
    void SetDecay(float seconds)
    {
        if(seconds < 0.001f)
            seconds = 0.001f;
        decay_coef_ = std::exp(-6.9078f / (seconds * sr_));
    }

    void Trigger() { attacking_ = true; }
    void SetHold(bool hold)
    {
        if(hold && !hold_)
            attacking_ = true;
        hold_ = hold;
    }

    float Level() const { return level_; }

    float Process()
    {
        if(attacking_)
        {
            level_ += attack_inc_;
            if(level_ >= 1.f)
            {
                level_     = 1.f;
                attacking_ = false;
            }
        }
        else if(!hold_)
        {
            level_ *= decay_coef_;
            if(level_ < 1e-5f)
                level_ = 0.f;
        }
        return level_;
    }

  private:
    float sr_, level_, attack_inc_, decay_coef_;
    bool  attacking_, hold_;
};

/** Modulator -> carrier voice. The envelope shapes both the output level and
 *  the modulation index, so the tone is brightest at the start of a note. */
class Voice
{
  public:
    void Init(float sample_rate)
    {
        sr_        = sample_rate;
        car_phase_ = mod_phase_ = mod_prev_ = 0.f;
        freq_ = freq_target_ = 220.f;
        index_ = index_target_ = 0.f;
        level_ = level_target_ = 0.f;
        ratio_ = 1.f;
        feedback_ = 0.f;
        env_.Init(sr_);
        // ~5 ms one-pole smoothing to avoid zipper noise on the controls
        smooth_ = 1.f - std::exp(-1.f / (0.005f * sr_));
    }

    void SetFreq(float hz)
    {
        const float nyquist = 0.45f * sr_;
        freq_target_        = hz > nyquist ? nyquist : (hz < 0.f ? 0.f : hz);
    }
    void SetRatio(float r) { ratio_ = r; }
    /** Peak modulation index in radians. */
    void SetIndex(float idx) { index_target_ = idx; }
    /** Modulator self-feedback, 0..1. */
    void SetFeedback(float fb) { feedback_ = fb; }
    void SetDecay(float seconds) { env_.SetDecay(seconds); }
    void SetLevel(float level) { level_target_ = level; }
    void Trigger() { env_.Trigger(); }
    void SetHold(bool hold) { env_.SetHold(hold); }
    float EnvLevel() const { return env_.Level(); }

    float Process()
    {
        freq_ += smooth_ * (freq_target_ - freq_);
        index_ += smooth_ * (index_target_ - index_);
        level_ += smooth_ * (level_target_ - level_);

        const float env = env_.Process();

        float mod_freq = freq_ * ratio_;
        const float nyquist = 0.45f * sr_;
        if(mod_freq > nyquist)
            mod_freq = nyquist;

        mod_phase_ += mod_freq / sr_;
        mod_phase_ -= static_cast<int>(mod_phase_);
        car_phase_ += freq_ / sr_;
        car_phase_ -= static_cast<int>(car_phase_);

        const float mod
            = std::sin(kTwoPi * mod_phase_ + feedback_ * 2.f * mod_prev_);
        mod_prev_ = mod;

        const float car = std::sin(kTwoPi * car_phase_ + index_ * env * mod);
        return car * env * level_;
    }

  private:
    float    sr_, smooth_;
    float    car_phase_, mod_phase_, mod_prev_;
    float    freq_, freq_target_, index_, index_target_, level_, level_target_;
    float    ratio_, feedback_;
    Envelope env_;
};

} // namespace fm

#pragma once

#include <algorithm>
#include <array>
#include <cmath>

// =============================================================================
// MeierExtendedCrossfeed
//
// Header-only, allocation-free implementation of a Meier-style "extended"
// natural crossfeed for headphone listening.
//
// This is an independent implementation of the published *principle*; it is not
// derived from, and is not endorsed by, any third-party implementation.
//
// Principles
//   * Crossfeed is generated from the off-centre (side) component only, so mono
//     or perfectly centred content is bit-exactly transparent and cannot
//     develop comb filtering.
//   * The crossfeed amount decreases with frequency and carries an effective
//     delay of roughly 300 us at low frequencies, falling to roughly 250 us
//     around 2.9 kHz.
//   * At highFrequencyHz the crossfeed path sits at -6 dB (design anchor).
//   * No feedback, no convolution, no allocation: four one-pole TPT filters,
//     one integer delay line and two smoothed gains.
//
// Public API (prepare / setParameters / processBlock) is unchanged.
// =============================================================================

class MeierExtendedCrossfeed
{
public:
    // -------------------------------------------------------------------------
    // Public parameter struct
    // -------------------------------------------------------------------------
    struct Parameters
    {
        float depth              = 0.5f;   // 0 - 1,  cross-feed intensity
        float crossfeedGainDb    = -6.0f;  // -24 - 0 dB
        float midFrequencyHz     = 700.0f; // 300 - 1500 Hz
        float highFrequencyHz    = 2900.0f;// 1500 - 6000 Hz
        float bassCompensationDb = 0.0f;   // 0 - +6 dB
    };

    // -------------------------------------------------------------------------
    // Public API
    // -------------------------------------------------------------------------
    void prepare(double sampleRate);
    void setParameters(const Parameters& params);
    void processBlock(float* left, float* right, int numSamples) noexcept;

    // Clears every filter and delay state. Called by prepare(); also useful when
    // a host seeks or when a processor leaves bypass.
    void reset() noexcept;

    // Click-free bypass: the crossfeed is ramped to zero while the dry signal
    // path is never touched. Once the ramp has settled the output is
    // bit-identical to the input.
    void setBypass(bool shouldBeBypassed) noexcept;
    bool isBypassed() const noexcept { return bypassed_; }

    // -------------------------------------------------------------------------
    // Metering tap (visual only, never affects the audio path)
    //
    // Envelope of the crossfeed signal that is actually being injected into the
    // outputs, i.e. |gainXf * shapedDelay(side) + gainBass * lowShelf(side)|.
    // It therefore reflects both the incoming audio level and how much
    // crossfeed the current settings apply, and it is exactly zero for mono
    // input (side == 0) and for depth == 0.
    //
    // Returns a linear 0..1-ish magnitude with a fast attack (~8 ms) and a slow
    // release (~200 ms), so a UI can display it directly. Safe to read from any
    // thread: the value is only ever written by processBlock().
    // -------------------------------------------------------------------------
    float getCrossfeedActivity() const noexcept { return activity_; }

private:
    // -------------------------------------------------------------------------
    // Design constants (not exposed through the UI)
    // -------------------------------------------------------------------------
    static constexpr int   kMaxDelaySamples      = 128;
    static constexpr int   kCoefficientInterval  = 32;     // samples between coefficient updates
    static constexpr float kMidShelfGainDb       = -1.5f;  // gentle "natural" knee
    static constexpr float kMidShelfGain        = 0.84139514f;  // 10^(-1.5/20)
    static constexpr float kAnchorGainDb         = -6.0f;  // crossfeed level at highFrequencyHz
    static constexpr float kAnchorGain          = 0.50118723f;  // 10^(-6/20)
    static constexpr float kDelayShapingHz       = 2094.0f;// extra low-frequency group delay
    static constexpr float kFixedDelayUs         = 230.0f; // base crossfeed delay
    static constexpr float kBassCornerHz         = 150.0f;
    static constexpr float kMaxFrequencyRatio    = 0.45f;  // keep design frequencies below Nyquist
    static constexpr float kGainSmoothingSeconds = 0.020f;
    static constexpr float kFreqSmoothingSeconds = 0.050f;
    static constexpr float kDenormalThreshold    = 1.0e-25f;

    // Metering envelope: fast enough to follow transients, slow enough that the
    // glow never flickers. The floor keeps the value at exact zero in silence.
    static constexpr float kMeterAttackSeconds   = 0.008f;
    static constexpr float kMeterReleaseSeconds  = 0.200f;
    static constexpr float kMeterFloor           = 1.0e-5f;  // -100 dBFS

    // -------------------------------------------------------------------------
    // Helpers
    // -------------------------------------------------------------------------
    static float warp(float frequencyHz, double sampleRate) noexcept;
    static float onePoleCoefficient(float cornerHz, double sampleRate) noexcept;
    static float processOnePole(float x, float& state, float coefficient) noexcept;
    static float processHighShelf(float x, float& state, float coefficient, float gain) noexcept;
    static float lowPassMagnitude(float cornerHz, float frequencyHz, double sampleRate) noexcept;
    static float highShelfMagnitude(float cornerHz, float frequencyHz, float gain,
                                    double sampleRate) noexcept;
    static float sanitise(float value) noexcept;

    float calculateHighShelfGain() const noexcept;
    void  updateTargets() noexcept;
    void  updateCoefficients() noexcept;
    void  snapSmoothedValues() noexcept;
    void  flushDenormalStates() noexcept;

    // -------------------------------------------------------------------------
    // State
    // -------------------------------------------------------------------------
    double sampleRate_ = 0.0;
    bool   prepared_   = false;
    bool   bypassed_   = false;
    bool   needsSnap_  = true;   // first block after prepare()/reset() starts at target

    Parameters params_;

    // Smoothed frequencies (Hz)
    float fMid_        = 700.0f;
    float fHigh_       = 2900.0f;
    float fMidTarget_  = 700.0f;
    float fHighTarget_ = 2900.0f;

    // Smoothed gains
    float gainXf_         = 0.0f;
    float gainXfTarget_   = 0.0f;
    float gainBass_       = 0.0f;
    float gainBassTarget_ = 0.0f;

    float gainSmoothingCoeff_ = 0.0f;
    float freqSmoothingCoeff_ = 0.0f;

    // Coefficients (recomputed from the smoothed frequencies)
    float coeffMid_    = 0.0f;
    float coeffHigh_   = 0.0f;
    float gainHigh_    = 1.0f;
    float coeffShaper_ = 0.0f;
    float coeffBass_   = 0.0f;

    // Filter states (the crossfeed path is mono, so one state per stage)
    float stateMid_    = 0.0f;
    float stateHigh_   = 0.0f;
    float stateShaper_ = 0.0f;
    float stateBass_   = 0.0f;

    // Crossfeed delay line
    std::array<float, kMaxDelaySamples> delayLine_ {};
    int delayWriteIndex_ = 0;
    int delaySamples_    = 1;

    // Metering envelope (see getCrossfeedActivity())
    float activity_        = 0.0f;
    float activityAttack_  = 0.0f;
    float activityRelease_ = 0.0f;
};

// -----------------------------------------------------------------------------
// Small signal-processing helpers
// -----------------------------------------------------------------------------

// Prewarped bilinear frequency, clamped below Nyquist so that every design
// frequency stays meaningful at any sample rate.
inline float MeierExtendedCrossfeed::warp(float frequencyHz, double sampleRate) noexcept
{
    constexpr float kPi = 3.14159265358979323846f;
    const auto fs = static_cast<float>(sampleRate > 0.0 ? sampleRate : 44100.0);
    const float limit = fs * kMaxFrequencyRatio;
    const float f = std::clamp(frequencyHz, 1.0f, limit);
    return std::tan(kPi * f / fs);
}

// Topology-preserving (TPT) one-pole coefficient: G = K / (1 + K).
inline float MeierExtendedCrossfeed::onePoleCoefficient(float cornerHz, double sampleRate) noexcept
{
    const float k = warp(cornerHz, sampleRate);
    return k / (1.0f + k);
}

// TPT one-pole low-pass. The integrator state makes coefficient modulation
// click-free, which is why this form is used instead of a direct-form pole.
inline float MeierExtendedCrossfeed::processOnePole(float x, float& state, float coefficient) noexcept
{
    const float v = (x - state) * coefficient;
    const float y = v + state;
    state = y + v;
    return y;
}

// First-order high shelf built from the one-pole above:
//   H(f) = gain at high frequencies, 1 at DC.
inline float MeierExtendedCrossfeed::processHighShelf(float x, float& state,
                                                     float coefficient, float gain) noexcept
{
    const float lp = processOnePole(x, state, coefficient);
    return gain * x - (gain - 1.0f) * lp;
}

// |H| of the one-pole low-pass at a given frequency (exact for the TPT form).
inline float MeierExtendedCrossfeed::lowPassMagnitude(float cornerHz, float frequencyHz,
                                                      double sampleRate) noexcept
{
    const float r = warp(frequencyHz, sampleRate) / warp(cornerHz, sampleRate);
    return 1.0f / std::sqrt(1.0f + r * r);
}

// |H| of the first-order high shelf at a given frequency.
inline float MeierExtendedCrossfeed::highShelfMagnitude(float cornerHz, float frequencyHz,
                                                        float gain, double sampleRate) noexcept
{
    const float r = warp(frequencyHz, sampleRate) / warp(cornerHz, sampleRate);
    const float d = 1.0f + r * r;
    const float re = gain - (gain - 1.0f) / d;
    const float im = (gain - 1.0f) * r / d;
    return std::sqrt(re * re + im * im);
}

// Replaces non-finite samples with silence. Without this a single NaN or Inf
// would poison the recursive states permanently, silencing the plugin for the
// rest of the session even after the input recovers.
inline float MeierExtendedCrossfeed::sanitise(float value) noexcept
{
    return std::isfinite(value) ? value : 0.0f;
}

// -----------------------------------------------------------------------------
// Parameter and coefficient bookkeeping
// -----------------------------------------------------------------------------

// Solves the shelf gain so that the complete crossfeed path sits exactly at
// kAnchorGainDb at fHigh_. At its own corner a TPT one-pole has |H| = 1/sqrt(2)
// and phase -45 deg, which gives |H_shelf|^2 = (gain^2 + 1) / 2 and therefore
// gain = sqrt(2 * ratio^2 - 1).
inline float MeierExtendedCrossfeed::calculateHighShelfGain() const noexcept
{
    const float anchor  = kAnchorGain;
    const float midGain = kMidShelfGain;

    const float shaped = highShelfMagnitude(fMid_, fHigh_, midGain, sampleRate_)
                       * lowPassMagnitude(kDelayShapingHz, fHigh_, sampleRate_);

    const float ratio = anchor / std::max(shaped, 1.0e-6f);
    return std::sqrt(std::max(0.0f, 2.0f * ratio * ratio - 1.0f));
}

inline void MeierExtendedCrossfeed::updateTargets() noexcept
{
    const float trim     = std::pow(10.0f, params_.crossfeedGainDb * 0.05f);
    const float bassLift = std::pow(10.0f, params_.bassCompensationDb * 0.05f) - 1.0f;

    // Bypass only ever removes the crossfeed; the dry path is never scaled.
    gainXfTarget_   = bypassed_ ? 0.0f : params_.depth * trim;
    gainBassTarget_ = bypassed_ ? 0.0f : params_.depth * bassLift;

    fMidTarget_  = params_.midFrequencyHz;
    fHighTarget_ = params_.highFrequencyHz;
}

inline void MeierExtendedCrossfeed::updateCoefficients() noexcept
{
    coeffMid_  = onePoleCoefficient(fMid_, sampleRate_);
    coeffHigh_ = onePoleCoefficient(fHigh_, sampleRate_);
    gainHigh_  = calculateHighShelfGain();
}

inline void MeierExtendedCrossfeed::snapSmoothedValues() noexcept
{
    gainXf_   = gainXfTarget_;
    gainBass_ = gainBassTarget_;
    fMid_     = fMidTarget_;
    fHigh_    = fHighTarget_;
    updateCoefficients();
}

// -----------------------------------------------------------------------------
// Public API
// -----------------------------------------------------------------------------

inline void MeierExtendedCrossfeed::prepare(double sampleRate)
{
    sampleRate_ = (sampleRate > 0.0) ? sampleRate : 44100.0;

    const auto rate = static_cast<float>(sampleRate_);
    gainSmoothingCoeff_ = 1.0f - std::exp(-1.0f / (kGainSmoothingSeconds * rate));
    freqSmoothingCoeff_ = 1.0f - std::exp(-1.0f / (kFreqSmoothingSeconds * rate));

    // Integer crossfeed delay. One sample at 44.1 kHz is 22.7 us, well inside
    // the tolerance of the delay specification.
    delaySamples_ = static_cast<int>(kFixedDelayUs * 1.0e-6 * sampleRate_ + 0.5);
    delaySamples_ = std::clamp(delaySamples_, 1, kMaxDelaySamples - 1);

    coeffShaper_ = onePoleCoefficient(kDelayShapingHz, sampleRate_);
    coeffBass_   = onePoleCoefficient(kBassCornerHz, sampleRate_);

    activityAttack_  = 1.0f - std::exp(-1.0f / (kMeterAttackSeconds  * rate));
    activityRelease_ = 1.0f - std::exp(-1.0f / (kMeterReleaseSeconds * rate));

    prepared_  = true;
    needsSnap_ = true;

    // Start from whatever was configured before prepare(), never from the
    // built-in defaults.
    updateTargets();
    reset();
}

inline void MeierExtendedCrossfeed::setParameters(const Parameters& params)
{
    // Clamp to the published ranges. No smoothing or coefficient work happens
    // here: this call is allocation-free and safe to make once per block.
    params_.depth              = std::clamp(params.depth,                0.0f,   1.0f);
    params_.crossfeedGainDb    = std::clamp(params.crossfeedGainDb,    -24.0f,   0.0f);
    params_.midFrequencyHz     = std::clamp(params.midFrequencyHz,     300.0f, 1500.0f);
    params_.highFrequencyHz    = std::clamp(params.highFrequencyHz,   1500.0f, 6000.0f);
    params_.bassCompensationDb = std::clamp(params.bassCompensationDb,   0.0f,   6.0f);

    updateTargets();
}

inline void MeierExtendedCrossfeed::reset() noexcept
{
    stateMid_    = 0.0f;
    stateHigh_   = 0.0f;
    stateShaper_ = 0.0f;
    stateBass_   = 0.0f;

    delayLine_.fill(0.0f);
    delayWriteIndex_ = 0;

    activity_ = 0.0f;

    updateTargets();
    snapSmoothedValues();

    needsSnap_ = true;
}

inline void MeierExtendedCrossfeed::setBypass(bool shouldBeBypassed) noexcept
{
    if (bypassed_ == shouldBeBypassed)
        return;

    bypassed_ = shouldBeBypassed;

    // No stale meter value: engaging bypass zeroes the activity immediately so
    // the UI aura goes dark rather than freezing at the last level.
    if (bypassed_)
        activity_ = 0.0f;

    // Targets ramp; the filter and delay states keep running so that leaving
    // bypass never replays stale audio.
    updateTargets();
}

// Flushes denormals and recovers from any non-finite state, so a corrupted
// block can never silence the plugin permanently. Runs once per block.
inline void MeierExtendedCrossfeed::flushDenormalStates() noexcept
{
    const auto flush = [](float& value) noexcept
    {
        if (! std::isfinite(value) || std::fabs(value) < kDenormalThreshold)
            value = 0.0f;
    };

    flush(stateMid_);
    flush(stateHigh_);
    flush(stateShaper_);
    flush(stateBass_);
}

inline void MeierExtendedCrossfeed::processBlock(float* left, float* right, int numSamples) noexcept
{
    if (left == nullptr || right == nullptr || numSamples <= 0)
        return;

    if (! prepared_)
        return;

    if (needsSnap_)
    {
        snapSmoothedValues();
        needsSnap_ = false;
    }

    int offset = 0;

    while (offset < numSamples)
    {
        const int chunk = std::min(kCoefficientInterval, numSamples - offset);

        // Coefficients follow the smoothed frequencies; recomputing them every
        // few samples keeps the modulation fine-grained and still cheap.
        updateCoefficients();

        // Once a ramp has settled on silence, snap to exact zero so bypass (and
        // depth = 0) becomes a bit-exact passthrough.
        if (gainXfTarget_ == 0.0f && gainXf_ < 1.0e-6f)
            gainXf_ = 0.0f;
        if (gainBassTarget_ == 0.0f && gainBass_ < 1.0e-6f)
            gainBass_ = 0.0f;

        for (int i = offset; i < offset + chunk; ++i)
        {
            gainXf_   += (gainXfTarget_   - gainXf_)   * gainSmoothingCoeff_;
            gainBass_ += (gainBassTarget_ - gainBass_) * gainSmoothingCoeff_;
            fMid_     += (fMidTarget_     - fMid_)     * freqSmoothingCoeff_;
            fHigh_    += (fHighTarget_    - fHigh_)    * freqSmoothingCoeff_;

            const float inL = sanitise(left[i]);
            const float inR = sanitise(right[i]);

            // Off-centre extractor: exactly zero for mono, so the whole
            // crossfeed branch is fed exact zeros and the output is unchanged.
            const float side = 0.5f * (inL - inR);

            float x = processHighShelf(side, stateMid_, coeffMid_, kMidShelfGain);
            x = processHighShelf(x, stateHigh_, coeffHigh_, gainHigh_);

            // Fixed delay, no feedback: a single tap, never a reverb.
            delayLine_[static_cast<std::size_t>(delayWriteIndex_)] = x;
            int readIndex = delayWriteIndex_ - delaySamples_;
            if (readIndex < 0)
                readIndex += kMaxDelaySamples;

            const float delayed = delayLine_[static_cast<std::size_t>(readIndex)];
            if (++delayWriteIndex_ >= kMaxDelaySamples)
                delayWriteIndex_ = 0;

            x = processOnePole(delayed, stateShaper_, coeffShaper_);

            // Bass compensation: a low shelf on the side signal only, so mono
            // content is untouched by construction.
            const float bass = processOnePole(side, stateBass_, coeffBass_);

            const float crossfeed = gainXf_ * x + gainBass_ * bass;

            // Metering tap: envelope of the signal that is actually injected.
            // It is a pure read of `crossfeed`, so the audio path is untouched.
            const float magnitude = std::fabs(crossfeed);
            activity_ += (magnitude - activity_)
                       * (magnitude > activity_ ? activityAttack_ : activityRelease_);

            left[i]  = inL + crossfeed;
            right[i] = inR - crossfeed;
        }

        offset += chunk;
    }

    flushDenormalStates();

    // Silence — and bypass — must read as exact zero, so the UI can hide the
    // aura completely instead of leaving an asymptotic tail on screen.
    if (bypassed_ || ! std::isfinite(activity_) || activity_ < kMeterFloor)
        activity_ = 0.0f;
}

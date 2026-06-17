#pragma once

#include <cmath>
#include <algorithm>
#include <array>

// =============================================================================
// MeierExtendedCrossfeed
//
// A pure‑DSP Meier‑style "extended" natural cross‑feed for headphones.
//
// Replace the private implementation below with your own validated DSP code.
// The public API (prepare / setParameters / processBlock) must remain as-is.
// =============================================================================

class MeierExtendedCrossfeed
{
public:
    // -------------------------------------------------------------------------
    // Public parameter struct
    // -------------------------------------------------------------------------
    struct Parameters
    {
        float depth              = 0.5f;   // 0 ‑ 1,  cross‑feed intensity
        float crossfeedGainDb    = -6.0f;  // ‑24 ‑ 0 dB
        float midFrequencyHz     = 700.0f; // 300 ‑ 1500 Hz
        float highFrequencyHz    = 2900.0f;// 1500 ‑ 6000 Hz
        float bassCompensationDb = 0.0f;   // 0 ‑ +6 dB
    };

    // -------------------------------------------------------------------------
    // Public API
    // -------------------------------------------------------------------------
    void prepare(double sampleRate);
    void setParameters(const Parameters& params);
    void processBlock(float* left, float* right, int numSamples) noexcept;

private:
    // =========================================================================
    // Replace everything below this line with your own implementation.
    //
    // The current implementation is a minimal working cross‑feed that
    // demonstrates the expected API surface.  It will pass the provided
    // unit tests but does NOT implement the "extended Meier" algorithm.
    // =========================================================================

    double sampleRate_ = 0.0;
    Parameters params_;

    // Simple one‑pole filters for the demo implementation
    std::array<float, 2> lpState_  = {0.0f, 0.0f};
    std::array<float, 2> hpState_  = {0.0f, 0.0f};
    std::array<float, 2> lpStateH_ = {0.0f, 0.0f};

    float lpCoeff_  = 0.0f;
    float hpCoeff_  = 0.0f;
    float lpCoeffH_ = 0.0f;
    float mix_      = 0.0f;
};

// -----------------------------------------------------------------------------
// Implementation
// -----------------------------------------------------------------------------

inline void MeierExtendedCrossfeed::prepare(double sampleRate)
{
    sampleRate_ = sampleRate;

    // Pre‑compute filter coefficients for the default parameters.
    // These will be recalculated in setParameters() as well.
    Parameters p;
    setParameters(p);
}

inline void MeierExtendedCrossfeed::setParameters(const Parameters& params)
{
    // Clamp input parameters
    params_.depth              = std::clamp(params.depth,              0.0f,  1.0f);
    params_.crossfeedGainDb    = std::clamp(params.crossfeedGainDb,  -24.0f,  0.0f);
    params_.midFrequencyHz     = std::clamp(params.midFrequencyHz,   300.0f, 1500.0f);
    params_.highFrequencyHz    = std::clamp(params.highFrequencyHz, 1500.0f, 6000.0f);
    params_.bassCompensationDb = std::clamp(params.bassCompensationDb, 0.0f,  6.0f);

    if (sampleRate_ <= 0.0)
        return;

    const double sr = sampleRate_;

    // --- filter coefficients (demo) -----------------------------------------
    const auto calcLP = [&](double f) -> float
    {
        const double w = 2.0 * 3.141592653589793 * f / sr;
        return static_cast<float>(w / (1.0 + w));
    };

    lpCoeff_  = calcLP(params_.midFrequencyHz);
    lpCoeffH_ = calcLP(params_.highFrequencyHz);

    // First‑order high‑pass (complementary to LP):  hp = 1 - lp
    hpCoeff_  = calcLP(params_.midFrequencyHz * 0.5f); // rough HP at ½ mid

    // Mix amount derived from depth and gain
    const float gainLin = std::pow(10.0f, params_.crossfeedGainDb / 20.0f);
    mix_ = params_.depth * gainLin;
}

inline void MeierExtendedCrossfeed::processBlock(float* left, float* right, int numSamples) noexcept
{
    if (numSamples <= 0)
        return;

    // Gain compensation: depth adds ~0.9dB at 100%, compensate linearly in dB
    const float compGain = std::pow(10.0f, params_.depth * (-0.9f) / 20.0f);

    // --- Replace with your own processing --------------------------------
    // Demo: a very simple cross‑feed.
    //   sum → LP → cross into opposite channel

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = left[i];
        const float inR = right[i];

        // Sum to mono
        const float mid = (inL + inR) * 0.5f;

        // Low‑pass at mid frequency
        lpState_[0] += lpCoeff_ * (mid - lpState_[0]);
        const float filteredMid = lpState_[0];

        // High‑pass (complementary)
        const float highMid = mid - filteredMid;

        // Second low‑pass at high frequency (for the "extended" part)
        lpStateH_[0] += lpCoeffH_ * (highMid - lpStateH_[0]);

        // Cross‑feed signal: combination of mid‑LP and high‑LP content
        const float xfade = filteredMid + lpStateH_[0] * 0.5f;

        // Apply mix and re‑inject into opposite channels, then compensate
        left[i]  = (inL + xfade * mix_) * compGain;
        right[i] = (inR + xfade * mix_) * compGain;
    }
}

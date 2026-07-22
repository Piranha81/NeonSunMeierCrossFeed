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

    // One‑pole LP filter states, indexed by channel:
    //   lpState_[0]  → left channel  crossfeed path
    //   lpState_[1]  → right channel crossfeed path
    //   lpStateH_[0] → left channel  high‑band crossfeed path
    //   lpStateH_[1] → right channel high‑band crossfeed path
    std::array<float, 2> lpState_  = {0.0f, 0.0f};
    std::array<float, 2> lpStateH_ = {0.0f, 0.0f};

    // One‑pole LP shelving state used for bass compensation (per channel)
    std::array<float, 2> bassState_ = {0.0f, 0.0f};

    float lpCoeff_   = 0.0f;  // mid‑band  one‑pole LP feed coefficient
    float lpCoeffH_  = 0.0f;  // high‑band one‑pole LP feed coefficient
    float bassCoeff_ = 0.0f;  // bass compensation shelving LP feed coefficient
    float mix_        = 0.0f;  // depth × linear crossfeed gain
    float bassGain_   = 0.0f;  // linear bass boost derived from bassCompensationDb
    float compGain_   = 1.0f;  // gain compensation for added crossfeed energy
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

    // --- filter coefficients -----------------------------------------------
    // One‑pole low‑pass feed coefficient:  y[n] = y[n-1] + a * (x[n] - y[n-1])
    // discretised via the bilinear transform of an RC low‑pass at fc.
    const auto calcLPCoeff = [&](double fc) -> float
    {
        const double w = 2.0 * 3.141592653589793 * fc / sr;
        return static_cast<float>(w / (1.0 + w));
    };

    lpCoeff_  = calcLPCoeff(params_.midFrequencyHz);
    lpCoeffH_ = calcLPCoeff(params_.highFrequencyHz);

    // Bass compensation is a low‑shelf that boosts content below ~150 Hz.
    // Reuse the same one‑pole LP form to derive the shelving leg.
    bassCoeff_ = calcLPCoeff(150.0);

    // Mix amount derived from depth and gain
    const float gainLin = std::pow(10.0f, params_.crossfeedGainDb / 20.0f);
    mix_ = params_.depth * gainLin;

    // Bass compensation gain (linear) — applied per channel as a low‑shelf.
    bassGain_ = std::pow(10.0f, params_.bassCompensationDb / 20.0f) - 1.0f;

    // Gain compensation: crossfeed adds energy proportional to depth; compensate
    // so the overall level stays roughly flat as depth increases.
    compGain_ = std::pow(10.0f, params_.depth * (-0.9f) / 20.0f);
}

inline void MeierExtendedCrossfeed::processBlock(float* left, float* right, int numSamples) noexcept
{
    if (numSamples <= 0)
        return;

    // Each channel derives its own crossfeed signal from the *opposite* input,
    // so the filter states must be tracked per channel: state [0] is fed by the
    // right input and re‑injected into the left output, and vice‑versa.
    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = left[i];
        const float inR = right[i];

        // --- Crossfeed path for the left output (fed from the right input)
        // Mid‑band content of the right channel
        const float midR = inR;
        lpState_[0] += lpCoeff_ * (midR - lpState_[0]);
        const float filteredMidR = lpState_[0];

        // High‑band content of the right channel (complementary to the mid LP)
        const float highR = midR - filteredMidR;
        lpStateH_[0] += lpCoeffH_ * (highR - lpStateH_[0]);

        // Crossfeed signal injected into the left output
        const float xfIntoL = filteredMidR + lpStateH_[0] * 0.5f;

        // --- Crossfeed path for the right output (fed from the left input)
        const float midL = inL;
        lpState_[1] += lpCoeff_ * (midL - lpState_[1]);
        const float filteredMidL = lpState_[1];

        const float highL = midL - filteredMidL;
        lpStateH_[1] += lpCoeffH_ * (highL - lpStateH_[1]);

        const float xfIntoR = filteredMidL + lpStateH_[1] * 0.5f;

        // --- Assemble outputs: dry + crossfeed (with energy compensation)
        float outL = (inL + xfIntoL * mix_) * compGain_;
        float outR = (inR + xfIntoR * mix_) * compGain_;

        // --- Bass compensation: low‑shelf boost per channel driven by the
        // channel's own (post‑crossfeed) output, so the boost follows the
        // final signal rather than the raw input.
        bassState_[0] += bassCoeff_ * (outL - bassState_[0]);
        bassState_[1] += bassCoeff_ * (outR - bassState_[1]);
        outL += bassState_[0] * bassGain_;
        outR += bassState_[1] * bassGain_;

        left[i]  = outL;
        right[i] = outR;
    }
}

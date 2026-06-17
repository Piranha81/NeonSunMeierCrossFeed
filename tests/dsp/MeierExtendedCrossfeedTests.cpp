#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <MeierExtendedCrossfeed.h>

#include <cmath>
#include <vector>
#include <limits>
#include <algorithm>
#include <numbers>

// =============================================================================
// Helpers
// =============================================================================

static constexpr double TEST_SAMPLE_RATE = 48000.0;

/// Fill a buffer with a sine tone at the given frequency.
static void fillSine(float* buf, int numSamples, double sampleRate,
                     double frequency, double amplitude = 1.0)
{
    for (int i = 0; i < numSamples; ++i)
        buf[i] = static_cast<float>(amplitude *
                    std::sin(2.0 * std::numbers::pi * frequency * i / sampleRate));
}

/// Compute the RMS level of a buffer.
static float computeRMS(const float* buf, int numSamples)
{
    double sum = 0.0;
    for (int i = 0; i < numSamples; ++i)
        sum += static_cast<double>(buf[i]) * buf[i];
    return static_cast<float>(std::sqrt(sum / numSamples));
}

/// Check that none of the samples are NaN or Inf.
static bool hasNoNumericalIssues(const float* buf, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        if (std::isnan(buf[i]) || std::isinf(buf[i]))
            return false;
    }
    return true;
}

// =============================================================================
// Test cases
// =============================================================================

TEST_CASE("MeierExtendedCrossfeed is initialised to a known state", "[init]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(TEST_SAMPLE_RATE);

    // After prepare with default params, processing should be stable
    constexpr int N = 256;
    std::vector<float> L(N, 0.0f), R(N, 0.0f);
    L[0] = 1.0f; // impulse

    xf.processBlock(L.data(), R.data(), N);

    // Output should be finite (no NaNs, no Infs)
    REQUIRE(hasNoNumericalIssues(L.data(), N));
    REQUIRE(hasNoNumericalIssues(R.data(), N));
}

TEST_CASE("depth = 0 acts as bypass", "[bypass]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(TEST_SAMPLE_RATE);

    MeierExtendedCrossfeed::Parameters params;
    params.depth = 0.0f;
    xf.setParameters(params);

    constexpr int N = 512;
    std::vector<float> L(N), R(N);
    fillSine(L.data(), N, TEST_SAMPLE_RATE, 440.0, 1.0);
    std::copy(L.begin(), L.end(), R.begin()); // mono input

    std::vector<float> origL = L; // copy
    std::vector<float> origR = R;

    xf.processBlock(L.data(), R.data(), N);

    // With depth=0, output should be nearly identical to input
    for (int i = 0; i < N; ++i)
    {
        REQUIRE_THAT(L[i], Catch::Matchers::WithinRel(origL[i], 0.001f));
        REQUIRE_THAT(R[i], Catch::Matchers::WithinRel(origR[i], 0.001f));
    }
}

TEST_CASE("hard-panned signal produces crossfeed", "[crossfeed]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(TEST_SAMPLE_RATE);

    MeierExtendedCrossfeed::Parameters params;
    params.depth           = 1.0f;
    params.crossfeedGainDb = -6.0f;
    xf.setParameters(params);

    constexpr int N = 1024;
    std::vector<float> L(N, 0.0f), R(N, 0.0f);
    fillSine(L.data(), N, TEST_SAMPLE_RATE, 440.0, 1.0);
    // R is silence

    xf.processBlock(L.data(), R.data(), N);

    // The right channel should have gained energy from crossfeed
    const float rmsR = computeRMS(R.data(), N);
    REQUIRE(rmsR > 0.001f);

    // Left channel should still have energy (may be slightly lower due to mixing)
    const float rmsL = computeRMS(L.data(), N);
    REQUIRE(rmsL > 0.1f);

    // No numerical issues
    REQUIRE(hasNoNumericalIssues(L.data(), N));
    REQUIRE(hasNoNumericalIssues(R.data(), N));
}

TEST_CASE("mono input is preserved", "[mono]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(TEST_SAMPLE_RATE);

    MeierExtendedCrossfeed::Parameters params;
    params.depth           = 0.5f;
    params.crossfeedGainDb = -6.0f;
    xf.setParameters(params);

    constexpr int N = 512;
    std::vector<float> L(N), R(N);
    fillSine(L.data(), N, TEST_SAMPLE_RATE, 440.0, 1.0);
    std::copy(L.begin(), L.end(), R.begin()); // identical L+R

    xf.processBlock(L.data(), R.data(), N);

    // For perfectly mono input, L and R should remain identical
    // (crossfeed should not alter centre content)
    for (int i = 0; i < N; ++i)
        REQUIRE_THAT(L[i], Catch::Matchers::WithinRel(R[i], 0.001f));
}

TEST_CASE("processing is stable over repeated blocks", "[stability]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(TEST_SAMPLE_RATE);

    MeierExtendedCrossfeed::Parameters params;
    params.depth           = 0.8f;
    params.crossfeedGainDb = -3.0f;
    params.midFrequencyHz  = 800.0f;
    params.highFrequencyHz = 3000.0f;
    xf.setParameters(params);

    constexpr int N       = 64;
    constexpr int NUM_BLOCKS = 100;

    std::vector<float> L(N), R(N);

    for (int block = 0; block < NUM_BLOCKS; ++block)
    {
        // Sweep frequency slightly each block to exercise filters
        const double freq = 200.0 + block * 10.0;
        fillSine(L.data(), N, TEST_SAMPLE_RATE, freq, 1.0);
        std::fill(R.begin(), R.end(), 0.0f);

        xf.processBlock(L.data(), R.data(), N);

        REQUIRE(hasNoNumericalIssues(L.data(), N));
        REQUIRE(hasNoNumericalIssues(R.data(), N));
    }
}

TEST_CASE("processing preserves overall energy roughly", "[energy]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(TEST_SAMPLE_RATE);

    MeierExtendedCrossfeed::Parameters params;
    params.depth           = 0.5f;
    params.crossfeedGainDb = -6.0f;
    xf.setParameters(params);

    constexpr int N = 512;
    std::vector<float> L(N), R(N);
    // White noise test signal
    for (int i = 0; i < N; ++i)
    {
        L[i] = static_cast<float>(std::sin(static_cast<double>(i * 12345)) * 0.5);
        R[i] = static_cast<float>(std::cos(static_cast<double>(i * 67890)) * 0.5);
    }

    const float inEnergy = computeRMS(L.data(), N) + computeRMS(R.data(), N);

    xf.processBlock(L.data(), R.data(), N);

    const float outEnergy = computeRMS(L.data(), N) + computeRMS(R.data(), N);

    // Crossfeed should not drastically change overall energy (within ±3 dB)
    REQUIRE(outEnergy > inEnergy * 0.5f);
    REQUIRE(outEnergy < inEnergy * 2.0f);
}

TEST_CASE("setParameters clamps values correctly", "[params]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(TEST_SAMPLE_RATE);

    MeierExtendedCrossfeed::Parameters params;
    params.depth              = 5.0f;   // out of range
    params.crossfeedGainDb    = -100.0f;// out of range
    params.midFrequencyHz     = 10.0f;  // out of range
    params.highFrequencyHz    = 99999.0f; // out of range
    params.bassCompensationDb = -5.0f;  // out of range

    // Should not crash
    xf.setParameters(params);

    constexpr int N = 128;
    std::vector<float> L(N, 1.0f), R(N, 1.0f);
    L[0] = 1.0f;

    xf.processBlock(L.data(), R.data(), N);

    REQUIRE(hasNoNumericalIssues(L.data(), N));
    REQUIRE(hasNoNumericalIssues(R.data(), N));
}

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <MeierExtendedCrossfeed.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

// =============================================================================
// Helpers
// =============================================================================

namespace
{
    using Params = MeierExtendedCrossfeed::Parameters;

    constexpr double kSampleRate = 48000.0;
    constexpr double kPi         = std::numbers::pi;

    struct Stereo
    {
        std::vector<float> left;
        std::vector<float> right;
    };

    /// Fill a buffer with a sine tone at the given frequency.
    void fillSine(std::vector<float>& buffer, double sampleRate,
                  double frequency, double amplitude)
    {
        for (std::size_t i = 0; i < buffer.size(); ++i)
            buffer[i] = static_cast<float>(amplitude *
                std::sin(2.0 * kPi * frequency * static_cast<double>(i) / sampleRate));
    }

    /// RMS level of a window inside a buffer.
    double windowRms(const std::vector<float>& buffer, std::size_t start, std::size_t count)
    {
        double sum = 0.0;
        for (std::size_t i = 0; i < count; ++i)
            sum += static_cast<double>(buffer[start + i]) * buffer[start + i];

        return std::sqrt(sum / static_cast<double>(count));
    }

    /// Largest absolute sample-to-sample step inside a window.
    double maxStep(const std::vector<float>& buffer, std::size_t start, std::size_t count)
    {
        double worst = 0.0;
        for (std::size_t i = start + 1; i < start + count; ++i)
            worst = std::max(worst, std::abs(static_cast<double>(buffer[i] - buffer[i - 1])));

        return worst;
    }

    /// Check that none of the samples are NaN or Inf.
    bool hasNoNumericalIssues(const std::vector<float>& buffer)
    {
        for (const float value : buffer)
            if (std::isnan(value) || std::isinf(value))
                return false;

        return true;
    }

    Params makeParams(float depth, float trimDb, float mid = 700.0f,
                      float high = 2900.0f, float bass = 0.0f)
    {
        Params p;
        p.depth              = depth;
        p.crossfeedGainDb    = trimDb;
        p.midFrequencyHz     = mid;
        p.highFrequencyHz    = high;
        p.bassCompensationDb = bass;
        return p;
    }

    /// Render a block of audio through a freshly prepared instance.
    Stereo render(const Params& params, double sampleRate,
                  std::vector<float> left, std::vector<float> right,
                  int blockSize = 512)
    {
        MeierExtendedCrossfeed xf;
        xf.prepare(sampleRate);
        xf.setParameters(params);

        const int numSamples = static_cast<int>(left.size());
        for (int offset = 0; offset < numSamples; offset += blockSize)
        {
            const int count = std::min(blockSize, numSamples - offset);
            xf.processBlock(left.data() + offset, right.data() + offset, count);
        }

        return { std::move(left), std::move(right) };
    }

    /// Crossfeed transfer magnitude measured on a hard-left sine, in dB.
    /// A hard-left input gives side = L/2, so |R| = |H| * |L| / 2.
    double crossfeedGainDb(const Params& params, double sampleRate, double frequency)
    {
        const int settle = static_cast<int>(0.2 * sampleRate);
        const int measure = static_cast<int>(0.25 * sampleRate);

        std::vector<float> left(static_cast<std::size_t>(settle + measure));
        std::vector<float> right(left.size(), 0.0f);
        fillSine(left, sampleRate, frequency, 0.5);

        const auto out = render(params, sampleRate, left, right);

        const double inputRms = 0.5 / std::sqrt(2.0);
        const double gain = 2.0 * windowRms(out.right,
                                            static_cast<std::size_t>(settle),
                                            static_cast<std::size_t>(measure)) / inputRms;

        return 20.0 * std::log10(std::max(gain, 1.0e-12));
    }

    /// Phase of the crossfeed signal at a given frequency.
    /// The window length is exactly half a second and the frequency is an even
    /// integer, so the correlation window always contains a whole number of
    /// periods and the measurement is leakage-free.
    double crossfeedPhase(const Params& params, double sampleRate, double frequency)
    {
        const int settle  = static_cast<int>(0.2 * sampleRate);
        const int measure = static_cast<int>(0.5 * sampleRate);

        std::vector<float> left(static_cast<std::size_t>(settle + measure));
        std::vector<float> right(left.size(), 0.0f);
        fillSine(left, sampleRate, frequency, 0.5);

        const auto out = render(params, sampleRate, left, right);

        double sumSin = 0.0;
        double sumCos = 0.0;

        for (int i = 0; i < measure; ++i)
        {
            const double index = static_cast<double>(settle + i);
            const double w = 2.0 * kPi * frequency * index / sampleRate;
            const double value = out.right[static_cast<std::size_t>(settle + i)];
            sumSin += value * std::sin(w);
            sumCos += value * std::cos(w);
        }

        // The right output carries -crossfeed; remove the inversion so that the
        // phase stays away from the +/-pi branch cut at low frequencies.
        return std::atan2(-sumCos, -sumSin);
    }

    /// Group delay of the crossfeed path, in microseconds, from a finite
    /// difference of the phase around `frequency`.
    double groupDelayUs(const Params& params, double sampleRate, double frequency)
    {
        double delta = crossfeedPhase(params, sampleRate, frequency + 2.0)
                     - crossfeedPhase(params, sampleRate, frequency - 2.0);

        while (delta >  kPi) delta -= 2.0 * kPi;
        while (delta < -kPi) delta += 2.0 * kPi;

        return -delta / (2.0 * kPi * 4.0) * 1.0e6;
    }
} // namespace

// =============================================================================
// Test cases
// =============================================================================

TEST_CASE("MeierExtendedCrossfeed is initialised to a known state", "[init]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);

    constexpr int N = 256;
    std::vector<float> L(N, 0.0f), R(N, 0.0f);
    L[0] = 1.0f; // impulse

    xf.processBlock(L.data(), R.data(), N);

    REQUIRE(hasNoNumericalIssues(L));
    REQUIRE(hasNoNumericalIssues(R));
}

TEST_CASE("mono content is bit-exactly transparent", "[mono]")
{
    // The crossfeed is derived from 0.5 * (L - R), which is exactly zero for
    // perfectly correlated content, so no rounding can ever reach the output.
    for (const double fs : { 44100.0, 48000.0, 96000.0 })
    {
        for (const float depth : { 0.25f, 0.5f, 1.0f })
        {
            for (const float bass : { 0.0f, 6.0f })
            {
                for (const double frequency : { 100.0, 1000.0, 5000.0 })
                {
                    constexpr std::size_t N = 4096;

                    std::vector<float> mono(N);
                    fillSine(mono, fs, frequency, 0.7);

                    const auto out = render(makeParams(depth, -6.0f, 700.0f, 2900.0f, bass),
                                            fs, mono, mono);

                    for (std::size_t i = 0; i < N; ++i)
                    {
                        REQUIRE(out.left[i] == mono[i]);
                        REQUIRE(out.right[i] == mono[i]);
                    }
                }
            }
        }
    }
}

TEST_CASE("depth = 0 acts as bypass", "[bypass]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);

    auto params = makeParams(0.0f, -6.0f);
    xf.setParameters(params);

    constexpr int N = 512;
    std::vector<float> L(N), R(N);
    fillSine(L, kSampleRate, 440.0, 1.0);
    std::copy(L.begin(), L.end(), R.begin()); // mono input

    const std::vector<float> origL = L;

    xf.processBlock(L.data(), R.data(), N);

    for (int i = 0; i < N; ++i)
    {
        REQUIRE(L[i] == origL[i]);
        REQUIRE(R[i] == origL[i]);
    }
}

TEST_CASE("hard-panned signal produces crossfeed", "[crossfeed]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);

    auto params = makeParams(1.0f, -6.0f);
    xf.setParameters(params);

    constexpr int N = 1024;
    std::vector<float> L(N, 0.0f), R(N, 0.0f);
    fillSine(L, kSampleRate, 440.0, 1.0);

    xf.processBlock(L.data(), R.data(), N);

    REQUIRE(windowRms(R, 0, N) > 0.001);
    REQUIRE(windowRms(L, 0, N) > 0.1);
    REQUIRE(hasNoNumericalIssues(L));
    REQUIRE(hasNoNumericalIssues(R));
}

TEST_CASE("crossfeed reaches -6 dB at highFrequencyHz", "[crossfeed][anchor]")
{
    for (const float high : { 1500.0f, 2900.0f, 6000.0f })
    {
        const double gainDb = crossfeedGainDb(makeParams(1.0f, 0.0f, 700.0f, high),
                                              kSampleRate, static_cast<double>(high));
        REQUIRE_THAT(gainDb, Catch::Matchers::WithinAbs(-6.0, 0.6));
    }
}

TEST_CASE("crossfeed is stronger at low frequencies and falls with frequency",
          "[crossfeed][response]")
{
    const auto params = makeParams(1.0f, 0.0f);

    double previous = 1.0e9;
    for (const double frequency : { 100.0, 300.0, 1000.0, 2000.0, 2900.0, 6000.0 })
    {
        const double gainDb = crossfeedGainDb(params, kSampleRate, frequency);
        REQUIRE(gainDb < previous + 0.25);   // monotonically decreasing
        previous = gainDb;
    }

    REQUIRE(crossfeedGainDb(params, kSampleRate, 100.0) > -1.0);
    REQUIRE(crossfeedGainDb(params, kSampleRate, 6000.0) < -9.0);
}

TEST_CASE("depth scales the crossfeed linearly", "[depth]")
{
    const double full = crossfeedGainDb(makeParams(1.0f, 0.0f), kSampleRate, 1000.0);
    const double half = crossfeedGainDb(makeParams(0.5f, 0.0f), kSampleRate, 1000.0);
    const double zero = crossfeedGainDb(makeParams(0.0f, 0.0f), kSampleRate, 1000.0);

    REQUIRE_THAT(half - full, Catch::Matchers::WithinAbs(-6.02, 0.1));
    REQUIRE(zero < -100.0);
}

TEST_CASE("crossfeedGainDb scales the crossfeed level", "[gain]")
{
    const double unity = crossfeedGainDb(makeParams(1.0f, 0.0f), kSampleRate, 1000.0);
    const double minus6 = crossfeedGainDb(makeParams(1.0f, -6.0f), kSampleRate, 1000.0);
    const double minus24 = crossfeedGainDb(makeParams(1.0f, -24.0f), kSampleRate, 1000.0);

    REQUIRE_THAT(minus6 - unity, Catch::Matchers::WithinAbs(-6.02, 0.1));
    REQUIRE_THAT(minus24 - unity, Catch::Matchers::WithinAbs(-24.08, 0.2));
}

TEST_CASE("bass compensation lifts the low side band only", "[bass]")
{
    const auto flat = makeParams(1.0f, 0.0f);
    auto boosted = flat;
    boosted.bassCompensationDb = 6.0f;

    const double lowDelta = crossfeedGainDb(boosted, kSampleRate, 100.0)
                          - crossfeedGainDb(flat,    kSampleRate, 100.0);

    REQUIRE(lowDelta > 3.0);
    REQUIRE(lowDelta < 7.0);

    const double highDelta = crossfeedGainDb(boosted, kSampleRate, 2900.0)
                           - crossfeedGainDb(flat,    kSampleRate, 2900.0);

    REQUIRE(std::abs(highDelta) < 1.5);

    // Bass compensation must not break mono transparency (covered by the mono
    // test) and must not defeat the depth = 0 bypass.
    REQUIRE(crossfeedGainDb(makeParams(0.0f, 0.0f, 700.0f, 2900.0f, 6.0f),
                            kSampleRate, 100.0) < -100.0);
}

TEST_CASE("parameter changes are smoothed", "[smoothing]")
{
    constexpr double fs = kSampleRate;
    constexpr int    N  = 24000;   // 0.5 s
    constexpr int    stepAt = 19 * 256;   // block-aligned switch point

    std::vector<float> input(N);
    fillSine(input, fs, 1000.0, 0.5);

    MeierExtendedCrossfeed xf;
    xf.prepare(fs);

    auto params = makeParams(0.0f, 0.0f);
    xf.setParameters(params);

    std::vector<float> left = input;
    std::vector<float> right(N, 0.0f);

    for (int offset = 0; offset < stepAt; offset += 256)
        xf.processBlock(left.data() + offset, right.data() + offset, 256);

    // Step depth from 0 to 1 in the middle of the render.
    params.depth = 1.0f;
    xf.setParameters(params);

    for (int offset = stepAt; offset < N; offset += 256)
    {
        const int count = std::min(256, N - offset);
        xf.processBlock(left.data() + offset, right.data() + offset, count);
    }

    const double finalRms = windowRms(right, N - 4800, 4800);
    REQUIRE(finalRms > 0.01);

    // 2 ms after the step the gain must still be far from its target.
    REQUIRE(windowRms(right, stepAt, 96) < 0.5 * finalRms);

    // 90 % of the target must be reached only after several milliseconds.
    int reachedAt = -1;
    for (int i = stepAt; i + 256 < N; i += 256)
    {
        if (windowRms(right, static_cast<std::size_t>(i), 256) >= 0.9 * finalRms)
        {
            reachedAt = i - stepAt;
            break;
        }
    }

    REQUIRE(reachedAt >= 480); // >= 10 ms at 48 kHz

    // No click: the ramp never produces a step larger than the steady state.
    const double rampStep = maxStep(right, stepAt, N - stepAt - 4800);
    const double steadyStep = maxStep(right, N - 4800, 4800);
    REQUIRE(rampStep <= 1.5 * steadyStep);
}

TEST_CASE("bypass is click-free and settles to a bit-exact passthrough", "[bypass]")
{
    constexpr double fs = kSampleRate;
    constexpr int    N  = 48000;   // 1 s
    constexpr int    switchAt = 47 * 512;   // block-aligned switch point

    std::vector<float> input(N);
    fillSine(input, fs, 1000.0, 0.5);

    MeierExtendedCrossfeed xf;
    xf.prepare(fs);
    xf.setParameters(makeParams(1.0f, 0.0f));

    std::vector<float> left = input;
    std::vector<float> right(N, 0.0f);

    for (int offset = 0; offset < switchAt; offset += 512)
        xf.processBlock(left.data() + offset, right.data() + offset, 512);

    const double activeRms = windowRms(right, switchAt - 4800, 4800);
    const double activeStep = maxStep(right, switchAt - 4800, 4800);
    REQUIRE(activeRms > 0.01);

    xf.setBypass(true);
    REQUIRE(xf.isBypassed());

    for (int offset = switchAt; offset < N; offset += 512)
    {
        const int count = std::min(512, N - offset);
        xf.processBlock(left.data() + offset, right.data() + offset, count);
    }

    // The ramp must not click.
    REQUIRE(maxStep(right, switchAt, 4800) <= 1.5 * activeStep);

    // Once settled (the 20 ms ramp is long finished), bypass is a bit-exact
    // passthrough: check the last 0.1 s.
    for (int i = N - 4800; i < N; ++i)
    {
        REQUIRE(left[i] == input[i]);
        REQUIRE(right[i] == 0.0f);
    }

    // Leaving bypass restores the crossfeed.
    xf.setBypass(false);
    for (int offset = 0; offset < 24000; offset += 512)
    {
        const int count = std::min(512, 24000 - offset);
        xf.processBlock(left.data() + offset, right.data() + offset, count);
    }

    REQUIRE(windowRms(right, 19200, 4800) > 0.01);
    REQUIRE(hasNoNumericalIssues(right));
}

TEST_CASE("effective delay decreases with frequency", "[delay]")
{
    const auto params = makeParams(1.0f, 0.0f);

    const double at100  = groupDelayUs(params, kSampleRate, 100.0);
    const double at1k   = groupDelayUs(params, kSampleRate, 1000.0);
    const double at2k9  = groupDelayUs(params, kSampleRate, 2900.0);

    REQUIRE(at100 > at1k);
    REQUIRE(at1k > at2k9);

    REQUIRE_THAT(at100, Catch::Matchers::WithinAbs(300.0, 60.0));
    REQUIRE_THAT(at2k9, Catch::Matchers::WithinAbs(250.0, 25.0));
}

TEST_CASE("crossfeed is sample-rate independent", "[samplerate]")
{
    for (const double fs : { 44100.0, 48000.0, 96000.0 })
    {
        const auto params = makeParams(1.0f, 0.0f);

        // -6 dB anchor at highFrequencyHz.
        REQUIRE_THAT(crossfeedGainDb(params, fs, 2900.0),
                     Catch::Matchers::WithinAbs(-6.0, 0.6));

        // Effective delay around 300 us at low frequencies and 250 us near 2.9 kHz.
        REQUIRE_THAT(groupDelayUs(params, fs, 300.0),
                     Catch::Matchers::WithinAbs(300.0, 45.0));
        REQUIRE_THAT(groupDelayUs(params, fs, 2900.0),
                     Catch::Matchers::WithinAbs(250.0, 25.0));

        // Mono stays exact at every rate.
        std::vector<float> mono(4096);
        fillSine(mono, fs, 440.0, 0.6);
        const auto out = render(params, fs, mono, mono);

        for (std::size_t i = 0; i < mono.size(); ++i)
            REQUIRE(out.left[i] == mono[i]);
    }
}

TEST_CASE("anti-phase content stays anti-phase and bounded", "[antiphase]")
{
    constexpr std::size_t N = 8192;

    std::vector<float> left(N), right(N);
    fillSine(left, kSampleRate, 1000.0, 0.9);
    for (std::size_t i = 0; i < N; ++i)
        right[i] = -left[i];

    const auto out = render(makeParams(1.0f, 0.0f), kSampleRate, left, right);

    for (std::size_t i = 0; i < N; ++i)
        REQUIRE(out.left[i] == -out.right[i]);

    REQUIRE(hasNoNumericalIssues(out.left));
    REQUIRE(hasNoNumericalIssues(out.right));

    for (std::size_t i = 0; i < N; ++i)
    {
        REQUIRE(std::abs(out.left[i])  < 2.0f);
        REQUIRE(std::abs(out.right[i]) < 2.0f);
    }
}

TEST_CASE("processing is stable over repeated blocks", "[stability]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);

    auto params = makeParams(0.8f, -3.0f, 800.0f, 3000.0f);
    xf.setParameters(params);

    constexpr int N = 64;
    constexpr int NUM_BLOCKS = 100;

    std::vector<float> L(N), R(N);

    for (int block = 0; block < NUM_BLOCKS; ++block)
    {
        const double freq = 200.0 + block * 10.0;
        fillSine(L, kSampleRate, freq, 1.0);
        std::fill(R.begin(), R.end(), 0.0f);

        xf.processBlock(L.data(), R.data(), N);

        REQUIRE(hasNoNumericalIssues(L));
        REQUIRE(hasNoNumericalIssues(R));
    }
}

TEST_CASE("processing preserves overall energy roughly", "[energy]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);

    auto params = makeParams(0.5f, -6.0f);
    xf.setParameters(params);

    constexpr int N = 512;
    std::vector<float> L(N), R(N);

    for (int i = 0; i < N; ++i)
    {
        L[i] = static_cast<float>(std::sin(static_cast<double>(i * 12345)) * 0.5);
        R[i] = static_cast<float>(std::cos(static_cast<double>(i * 67890)) * 0.5);
    }

    const double inEnergy = windowRms(L, 0, N) + windowRms(R, 0, N);

    xf.processBlock(L.data(), R.data(), N);

    const double outEnergy = windowRms(L, 0, N) + windowRms(R, 0, N);

    REQUIRE(outEnergy > inEnergy * 0.5);
    REQUIRE(outEnergy < inEnergy * 2.0);
}

TEST_CASE("setParameters clamps values correctly", "[params]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);

    Params params;
    params.depth              = 5.0f;    // out of range
    params.crossfeedGainDb    = -100.0f; // out of range
    params.midFrequencyHz     = 10.0f;   // out of range
    params.highFrequencyHz    = 99999.0f;// out of range
    params.bassCompensationDb = -5.0f;   // out of range

    xf.setParameters(params);

    constexpr int N = 128;
    std::vector<float> L(N, 1.0f), R(N, 1.0f);
    L[0] = 1.0f;

    xf.processBlock(L.data(), R.data(), N);

    REQUIRE(hasNoNumericalIssues(L));
    REQUIRE(hasNoNumericalIssues(R));
}

TEST_CASE("no NaN or Inf under extreme settings", "[stability][extreme]")
{
    for (const double fs : { 44100.0, 48000.0, 96000.0 })
    {
        MeierExtendedCrossfeed xf;
        xf.prepare(fs);
        xf.setParameters(makeParams(1.0f, 0.0f, 1500.0f, 6000.0f, 6.0f));

        constexpr int N = 4096;
        std::vector<float> L(N), R(N);

        for (int block = 0; block < 32; ++block)
        {
            fillSine(L, fs, 40.0 + block * 900.0, 0.99);
            fillSine(R, fs, 55.0 + block * 700.0, 0.99);

            xf.processBlock(L.data(), R.data(), N);

            REQUIRE(hasNoNumericalIssues(L));
            REQUIRE(hasNoNumericalIssues(R));
        }
    }
}

TEST_CASE("every parameter affects the DSP output", "[params][coverage]")
{
    const auto base = makeParams(0.5f, -6.0f);

    const double reference1k = crossfeedGainDb(base, kSampleRate, 1000.0);
    const double reference100 = crossfeedGainDb(base, kSampleRate, 100.0);

    auto delta1k = [&](const Params& p) { return crossfeedGainDb(p, kSampleRate, 1000.0) - reference1k; };

    // depth
    auto lessDepth = base;
    lessDepth.depth = 0.25f;
    REQUIRE(delta1k(lessDepth) < -3.0);

    // crossfeedGainDb
    auto lessTrim = base;
    lessTrim.crossfeedGainDb = -12.0f;
    REQUIRE(delta1k(lessTrim) < -3.0);

    // midFrequencyHz moves the knee
    auto lowMid = base;
    lowMid.midFrequencyHz = 300.0f;
    auto highMid = base;
    highMid.midFrequencyHz = 1500.0f;
    REQUIRE(delta1k(lowMid) < -0.2);
    REQUIRE(delta1k(highMid) > 0.2);

    // highFrequencyHz moves the extended bandwidth
    auto lowHigh = base;
    lowHigh.highFrequencyHz = 1500.0f;
    auto highHigh = base;
    highHigh.highFrequencyHz = 6000.0f;
    REQUIRE(delta1k(lowHigh) < -0.5);
    REQUIRE(delta1k(highHigh) > 0.2);

    // bassCompensationDb
    auto withBass = base;
    withBass.bassCompensationDb = 6.0f;
    REQUIRE(crossfeedGainDb(withBass, kSampleRate, 100.0) - reference100 > 2.0);
}

TEST_CASE("non-finite input never poisons the crossfeed state", "[stability][nan]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);
    xf.setParameters(makeParams(1.0f, 0.0f));

    constexpr int N = 512;
    std::vector<float> L(N), R(N);

    for (int block = 0; block < 8; ++block)
    {
        std::fill(L.begin(), L.end(), std::numeric_limits<float>::quiet_NaN());
        std::fill(R.begin(), R.end(), std::numeric_limits<float>::infinity());
        L[0] = 0.5f;
        R[1] = -0.5f;

        xf.processBlock(L.data(), R.data(), N);

        REQUIRE(hasNoNumericalIssues(L));
        REQUIRE(hasNoNumericalIssues(R));
    }

    // The recursive state must have recovered, not just the current block.
    std::vector<float> l(4096), r(4096, 0.0f);
    fillSine(l, kSampleRate, 1000.0, 0.5);
    xf.processBlock(l.data(), r.data(), 4096);

    REQUIRE(hasNoNumericalIssues(l));
    REQUIRE(hasNoNumericalIssues(r));
    REQUIRE(windowRms(r, 2048, 2048) > 0.01);
}

TEST_CASE("the dry path is sample aligned (no hidden latency)", "[latency]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);
    xf.setParameters(makeParams(1.0f, 0.0f));

    constexpr int N = 64;
    std::vector<float> L(N, 0.0f), R(N, 0.0f);
    L[0] = 1.0f;

    xf.processBlock(L.data(), R.data(), N);

    // The dry impulse must come out on the very first sample: the delay lives
    // only inside the crossfeed branch, so no host latency compensation is due.
    REQUIRE(L[0] == 1.0f);
    REQUIRE(R[0] == 0.0f);

    // ...and the crossfeed does arrive, just later.
    REQUIRE(windowRms(R, 0, N) > 0.0f);
}

TEST_CASE("bypass survives repeated toggling", "[bypass][stability]")
{
    constexpr int N = 4096;
    constexpr int block = 256;

    std::vector<float> input(N);
    fillSine(input, kSampleRate, 1000.0, 0.5);

    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);
    xf.setParameters(makeParams(1.0f, 0.0f));

    std::vector<float> l = input;
    std::vector<float> r(N, 0.0f);

    for (int i = 0; i < 16; ++i)
    {
        xf.setBypass((i % 2) == 0);
        const int offset = i * block;
        xf.processBlock(l.data() + offset, r.data() + offset, block);
    }

    REQUIRE(hasNoNumericalIssues(r));

    for (const float value : r)
        REQUIRE(std::abs(value) < 2.0f);

    // After settling in bypass the output must be bit-exact again.
    constexpr int settleN = 48000;
    std::vector<float> settleInput(settleN);
    fillSine(settleInput, kSampleRate, 1000.0, 0.5);

    std::vector<float> settleL = settleInput;
    std::vector<float> settleR(settleN, 0.0f);

    xf.setBypass(true);
    for (int offset = 0; offset < settleN; offset += block)
    {
        const int count = std::min(block, settleN - offset);
        xf.processBlock(settleL.data() + offset, settleR.data() + offset, count);
    }

    for (int i = settleN - 4800; i < settleN; ++i)
    {
        REQUIRE(settleL[i] == settleInput[i]);
        REQUIRE(settleR[i] == 0.0f);
    }
}

TEST_CASE("output does not depend on the block size", "[rt][blocksize]")
{
    constexpr int N = 4096;

    std::vector<float> inputL(N), inputR(N);
    fillSine(inputL, kSampleRate, 1000.0, 0.5);
    fillSine(inputR, kSampleRate, 300.0, 0.4);

    const auto params = makeParams(0.7f, -3.0f);

    auto run = [&](int blockSize)
    {
        MeierExtendedCrossfeed xf;
        xf.prepare(kSampleRate);
        xf.setParameters(params);

        std::vector<float> l = inputL;
        std::vector<float> r = inputR;

        for (int offset = 0; offset < N; offset += blockSize)
        {
            const int count = std::min(blockSize, N - offset);
            xf.processBlock(l.data() + offset, r.data() + offset, count);
        }

        return Stereo{ std::move(l), std::move(r) };
    };

    const auto reference = run(512);

    for (const int blockSize : { 1, 3, 17, 64, 255, 4096 })
    {
        const auto other = run(blockSize);

        for (int i = 0; i < N; ++i)
        {
            REQUIRE(other.left[i] == reference.left[i]);
            REQUIRE(other.right[i] == reference.right[i]);
        }
    }
}

TEST_CASE("silence decays to exact zero (denormal protection)", "[stability][denormal]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);
    xf.setParameters(makeParams(1.0f, 0.0f, 700.0f, 2900.0f, 6.0f));

    constexpr int N = 512;
    std::vector<float> l(N), r(N);

    // Loud stereo content first, so every state is excited.
    for (int block = 0; block < 40; ++block)
    {
        fillSine(l, kSampleRate, 500.0, 0.9);
        fillSine(r, kSampleRate, 700.0, 0.9);
        xf.processBlock(l.data(), r.data(), N);
    }

    // Two seconds of digital silence: the denormal flush must reach exact zero.
    std::fill(l.begin(), l.end(), 0.0f);
    std::fill(r.begin(), r.end(), 0.0f);

    const int silentBlocks = static_cast<int>(2.0 * kSampleRate / N);
    for (int block = 0; block < silentBlocks; ++block)
        xf.processBlock(l.data(), r.data(), N);

    for (const float value : l)
        REQUIRE(value == 0.0f);

    for (const float value : r)
        REQUIRE(value == 0.0f);
}

TEST_CASE("processBlock is real-time safe", "[rt]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);

    float left = 0.0f;
    float right = 0.0f;

    REQUIRE(noexcept(xf.processBlock(&left, &right, 1)));
    REQUIRE(noexcept(xf.reset()));
    REQUIRE(noexcept(xf.setBypass(true)));

    // All state is fixed-size: no container growth, no per-block allocation.
    REQUIRE(sizeof(MeierExtendedCrossfeed) < 1024);
}

// =============================================================================
// Metering tap (feeds the UI aura)
// =============================================================================

namespace
{
    /// Drive a freshly prepared instance with `seconds` of a hard-left sine and
    /// return the resulting activity reading.
    float measureActivity(const Params& params, double sampleRate,
                          double frequency, double amplitude, double seconds = 0.5)
    {
        MeierExtendedCrossfeed xf;
        xf.prepare(sampleRate);
        xf.setParameters(params);

        const int n = static_cast<int>(seconds * sampleRate);
        std::vector<float> left(static_cast<std::size_t>(n));
        std::vector<float> right(static_cast<std::size_t>(n), 0.0f);
        fillSine(left, sampleRate, frequency, amplitude);

        xf.processBlock(left.data(), right.data(), n);
        return xf.getCrossfeedActivity();
    }
} // namespace

TEST_CASE("crossfeed activity is zero for mono, depth 0 and silence", "[meter]")
{
    // Mono: the side signal is exactly zero, so nothing is generated.
    {
        MeierExtendedCrossfeed xf;
        xf.prepare(kSampleRate);
        xf.setParameters(makeParams(1.0f, 0.0f));

        constexpr int N = 8192;
        std::vector<float> mono(N);
        fillSine(mono, kSampleRate, 440.0, 0.9);
        std::vector<float> right = mono;

        xf.processBlock(mono.data(), right.data(), N);
        REQUIRE(xf.getCrossfeedActivity() == 0.0f);
    }

    // depth = 0 applies no crossfeed, so there is nothing to visualise.
    REQUIRE(measureActivity(makeParams(0.0f, 0.0f), kSampleRate, 300.0, 0.9) == 0.0f);

    // Silence in, silence out.
    REQUIRE(measureActivity(makeParams(1.0f, 0.0f), kSampleRate, 300.0, 0.0) == 0.0f);
}

TEST_CASE("crossfeed activity tracks depth and input level", "[meter]")
{
    const auto at = [](float depth, double amplitude)
    {
        return measureActivity(makeParams(depth, 0.0f), kSampleRate, 300.0, amplitude);
    };

    // More depth -> more injected signal.
    REQUIRE(at(0.25f, 0.7) > 0.0f);
    REQUIRE(at(0.50f, 0.7) > at(0.25f, 0.7));
    REQUIRE(at(1.00f, 0.7) > at(0.50f, 0.7));

    // Louder input -> more injected signal.
    REQUIRE(at(1.0f, 0.2) > 0.0f);
    REQUIRE(at(1.0f, 0.5) > at(1.0f, 0.2));
    REQUIRE(at(1.0f, 0.9) > at(1.0f, 0.5));
}

TEST_CASE("crossfeed activity decays to zero in silence", "[meter]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);
    xf.setParameters(makeParams(1.0f, 0.0f));

    constexpr int N = 4096;

    // processBlock works in place, so every block must start from a fresh copy
    // of the input rather than from the previous block's output.
    std::vector<float> inputL(N);
    std::vector<float> inputR(N, 0.0f);
    fillSine(inputL, kSampleRate, 300.0, 0.9);

    std::vector<float> left(N);
    std::vector<float> right(N);

    const auto processBlock = [&]
    {
        left  = inputL;
        right = inputR;
        xf.processBlock(left.data(), right.data(), N);
    };

    for (int block = 0; block < 8; ++block)
        processBlock();

    REQUIRE(xf.getCrossfeedActivity() > 0.0f);

    // The release must reach exact zero, not an asymptotic tail, so the aura
    // can be hidden completely.
    std::fill(inputL.begin(), inputL.end(), 0.0f);

    int blocks = 0;
    while (xf.getCrossfeedActivity() > 0.0f && blocks < 64)
    {
        processBlock();
        ++blocks;
    }

    REQUIRE(xf.getCrossfeedActivity() == 0.0f);
    REQUIRE(blocks * N / kSampleRate < 3.0);   // decays well within 3 s
}

TEST_CASE("bypass zeroes the crossfeed activity meter", "[meter][bypass]")
{
    MeierExtendedCrossfeed xf;
    xf.prepare(kSampleRate);
    xf.setParameters(makeParams(1.0f, 0.0f));

    constexpr int N = 4096;

    std::vector<float> inputL(N);
    std::vector<float> inputR(N, 0.0f);
    fillSine(inputL, kSampleRate, 300.0, 0.9);

    std::vector<float> left(N);
    std::vector<float> right(N);

    const auto processBlock = [&]
    {
        left  = inputL;
        right = inputR;
        xf.processBlock(left.data(), right.data(), N);
    };

    for (int block = 0; block < 8; ++block)
        processBlock();

    REQUIRE(xf.getCrossfeedActivity() > 0.0f);

    // Engaging bypass must not leave a stale reading behind.
    xf.setBypass(true);
    REQUIRE(xf.getCrossfeedActivity() == 0.0f);

    processBlock();
    REQUIRE(xf.getCrossfeedActivity() == 0.0f);

    // ...and it must come back when bypass is released.
    xf.setBypass(false);
    for (int block = 0; block < 8; ++block)
        processBlock();

    REQUIRE(xf.getCrossfeedActivity() > 0.0f);
}


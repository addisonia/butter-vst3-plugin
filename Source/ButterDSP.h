#pragma once

#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

enum class ButterType : int
{
    Margarine = 0,
    Standard = 1,
    GrassFed = 2
};

class ButterDSP
{
public:
    ButterDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock, int numChannels)
    {
        sr = (sampleRate > 0.0) ? sampleRate : 44100.0;
        channels = juce::jlimit(1, 2, numChannels);
        maxBlock = juce::jmax(2048, samplesPerBlock * 2);

        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sr;
        spec.maximumBlockSize = static_cast<juce::uint32>(maxBlock);
        spec.numChannels = static_cast<juce::uint32>(channels);

        butterBodyShelf.prepare(spec);
        butterSoftMidPeak.prepare(spec);
        butterSilkHighShelf.prepare(spec);
        heatWarmthShelf.prepare(spec);
        saltPresenceShelf.prepare(spec);

        oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
            static_cast<size_t>(channels),
            2, // 4x oversampling
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
            true);
        oversampler->initProcessing(static_cast<size_t>(maxBlock));

        dcBlockers.assign(static_cast<size_t>(channels), DCBlocker{});
        saltDcBlockers.assign(static_cast<size_t>(channels), DCBlocker{});
        silkLpState.assign(static_cast<size_t>(channels), 0.0f);
        sizzleLpState.assign(static_cast<size_t>(channels), 0.0f);
        saltLpState.assign(static_cast<size_t>(channels), 0.0f);
        sagEnv.assign(static_cast<size_t>(channels), 0.0f);
        compEnv = 0.0f;

        smoothedAmount.reset(sr, 0.025);
        smoothedHeat.reset(sr, 0.025);
        smoothedInGain.reset(sr, 0.02);
        smoothedOutGain.reset(sr, 0.02);
        smoothedMasterVol.reset(sr, 0.02);

        lastType = -1;
        lastAmount = -1.0f;
        lastHeatExp = -1.0f;
        lastSalted = -1;

        inputRmsAtomic.store(0.0f, std::memory_order_relaxed);
        outputRmsAtomic.store(0.0f, std::memory_order_relaxed);
        gainReductionDbAtomic.store(0.0f, std::memory_order_relaxed);
    }

    void reset()
    {
        if (oversampler != nullptr)
            oversampler->reset();

        butterBodyShelf.reset();
        butterSoftMidPeak.reset();
        butterSilkHighShelf.reset();
        heatWarmthShelf.reset();
        saltPresenceShelf.reset();

        std::fill(dcBlockers.begin(), dcBlockers.end(), DCBlocker{});
        std::fill(saltDcBlockers.begin(), saltDcBlockers.end(), DCBlocker{});
        std::fill(silkLpState.begin(), silkLpState.end(), 0.0f);
        std::fill(sizzleLpState.begin(), sizzleLpState.end(), 0.0f);
        std::fill(saltLpState.begin(), saltLpState.end(), 0.0f);
        std::fill(sagEnv.begin(), sagEnv.end(), 0.0f);
        compEnv = 0.0f;
    }

    int getLatencySamples() const noexcept
    {
        return oversampler != nullptr ? static_cast<int>(oversampler->getLatencyInSamples()) : 0;
    }

    float getInputRms() const noexcept { return inputRmsAtomic.load(std::memory_order_relaxed); }
    float getOutputRms() const noexcept { return outputRmsAtomic.load(std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept { return gainReductionDbAtomic.load(std::memory_order_relaxed); }

    static float mapHeatExponential(float linearHeat) noexcept
    {
        const float h = juce::jlimit(0.0f, 1.0f, linearHeat);
        constexpr float k = 2.6f;
        const float denom = std::exp(k) - 1.0f;
        return (std::exp(k * h) - 1.0f) / denom;
    }

    void process(juce::AudioBuffer<float> &buffer,
                 int butterTypeIndex,
                 float amountNorm,
                 float heatNorm,
                 bool salted,
                 float inputGainDb,
                 float outputGainDb,
                 float masterVolDb)
    {
        const int numCh = juce::jmin(buffer.getNumChannels(), channels);
        const int numSamples = buffer.getNumSamples();
        if (numCh <= 0 || numSamples <= 0)
            return;

        int offset = 0;
        while (offset < numSamples)
        {
            const int chunk = juce::jmin(numSamples - offset, maxBlock);
            processChunk(buffer, offset, chunk, numCh, butterTypeIndex,
                         amountNorm, heatNorm, salted, inputGainDb, outputGainDb, masterVolDb);
            offset += chunk;
        }
    }

private:
    using FilterDuplicator = juce::dsp::ProcessorDuplicator<
        juce::dsp::IIR::Filter<float>,
        juce::dsp::IIR::Coefficients<float>>;

    struct DCBlocker
    {
        float x1 = 0.0f;
        float y1 = 0.0f;

        float process(float x) noexcept
        {
            const float y = x - x1 + 0.996f * y1;
            x1 = x;
            y1 = y;
            return y;
        }
    };

    void updateToneFilters(int typeIdx, float amount, float heatExp, bool salted)
    {
        const int saltedInt = salted ? 1 : 0;
        if (typeIdx == lastType && std::abs(amount - lastAmount) < 0.002f && std::abs(heatExp - lastHeatExp) < 0.002f && saltedInt == lastSalted)
        {
            return;
        }

        lastType = typeIdx;
        lastAmount = amount;
        lastHeatExp = heatExp;
        lastSalted = saltedInt;

        // BUTTER AMOUNT -> Soft, pillowy EQ voicing per butter type (30% stronger)
        constexpr float kButterBoostScale = 1.30f;

        float lowFreq = 135.0f;
        float lowMaxDb = 3.4f * kButterBoostScale;
        float midFreq = 3000.0f;
        float midCutDb = -3.6f * kButterBoostScale;
        float hiFreq = 6800.0f;
        float hiCutDb = -5.4f * kButterBoostScale;

        if (typeIdx == static_cast<int>(ButterType::Margarine))
        {
            lowFreq = 105.0f;
            lowMaxDb = 2.0f * kButterBoostScale;
            midFreq = 3350.0f;
            midCutDb = -2.4f * kButterBoostScale;
            hiFreq = 8400.0f;
            hiCutDb = -3.6f * kButterBoostScale;
        }
        else if (typeIdx == static_cast<int>(ButterType::GrassFed))
        {
            lowFreq = 175.0f;
            lowMaxDb = 4.6f * kButterBoostScale;
            midFreq = 2650.0f;
            midCutDb = -4.6f * kButterBoostScale;
            hiFreq = 5600.0f;
            hiCutDb = -6.8f * kButterBoostScale;
        }

        const float bodyBoost = amount * lowMaxDb;
        const float harshDip = amount * midCutDb;
        const float softRollOff = amount * hiCutDb;

        // SKILLET HEAT -> Adds warm analog low-mid bloom exponentially
        const float heatWarmDb = heatExp * 2.6f;

        // SALTED -> Subtle flaky top-mid lift to help the crunch cut through
        const float saltLiftDb = salted ? (1.35f + 0.55f * amount) : 0.0f;

        *butterBodyShelf.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf(
            sr, lowFreq, 0.68f, juce::Decibels::decibelsToGain(bodyBoost));

        *butterSoftMidPeak.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sr, midFreq, 0.82f, juce::Decibels::decibelsToGain(harshDip));

        *butterSilkHighShelf.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf(
            sr, hiFreq, 0.66f, juce::Decibels::decibelsToGain(softRollOff));

        *heatWarmthShelf.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf(
            sr, 230.0f, 0.65f, juce::Decibels::decibelsToGain(heatWarmDb));

        *saltPresenceShelf.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf(
            sr, 3800.0f, 0.72f, juce::Decibels::decibelsToGain(saltLiftDb));
    }

    void processChunk(juce::AudioBuffer<float> &buffer,
                      int startSample, int numSamples, int numCh,
                      int typeIdx, float amountNorm, float heatNorm,
                      bool salted, float inputGainDb, float outputGainDb,
                      float masterVolDb)
    {
        const float amtClamped = juce::jlimit(0.0f, 1.0f, amountNorm);
        const float heatClamped = juce::jlimit(0.0f, 1.0f, heatNorm);
        const float heatExpBlk = mapHeatExponential(heatClamped);
        const float targetVol = (masterVolDb <= -47.9f) ? 0.0f : juce::Decibels::decibelsToGain(masterVolDb);

        smoothedAmount.setTargetValue(amtClamped);
        smoothedHeat.setTargetValue(heatExpBlk);
        smoothedInGain.setTargetValue(juce::Decibels::decibelsToGain(inputGainDb));
        smoothedOutGain.setTargetValue(juce::Decibels::decibelsToGain(outputGainDb));
        smoothedMasterVol.setTargetValue(targetVol);

        // 1. Input Gain & Input RMS metering
        float inSumSq = 0.0f;
        for (int s = 0; s < numSamples; ++s)
        {
            const float g = smoothedInGain.getNextValue();
            for (int ch = 0; ch < numCh; ++ch)
            {
                float *ptr = buffer.getWritePointer(ch) + startSample;
                ptr[s] *= g;
                inSumSq += ptr[s] * ptr[s];
            }
        }
        const float inRms = std::sqrt(inSumSq / static_cast<float>(numSamples * numCh) + 1.0e-12f);
        inputRmsAtomic.store(inRms, std::memory_order_relaxed);

        // 2. SKILLET HEAT -> Exponential Warm Glue Compression
        float attMs = 15.0f, relMs = 130.0f, maxRatio = 3.6f, kneeDb = 13.0f, baseThresh = -8.0f;
        if (typeIdx == static_cast<int>(ButterType::Margarine))
        {
            attMs = 10.0f;
            relMs = 90.0f;
            maxRatio = 2.6f;
            kneeDb = 10.0f;
            baseThresh = -9.0f;
        }
        else if (typeIdx == static_cast<int>(ButterType::GrassFed))
        {
            attMs = 24.0f;
            relMs = 195.0f;
            maxRatio = 4.6f;
            kneeDb = 16.0f;
            baseThresh = -7.0f;
        }

        const float effAttMs = attMs * (0.72f + 0.58f * heatExpBlk);
        const float effRelMs = relMs * (0.78f + 0.52f * heatExpBlk);
        const float attCoeff = 1.0f - std::exp(-1.0f / (effAttMs * 0.001f * static_cast<float>(sr)));
        const float relCoeff = 1.0f - std::exp(-1.0f / (effRelMs * 0.001f * static_cast<float>(sr)));
        const float butterSynergy = 0.80f + 0.26f * amtClamped;

        float maxGrDb = 0.0f;

        for (int s = 0; s < numSamples; ++s)
        {
            const float amt = smoothedAmount.getNextValue();
            const float heatExp = smoothedHeat.getNextValue();
            juce::ignoreUnused(amt);

            const float compDrive = juce::jlimit(0.0f, 1.0f, heatExp * butterSynergy);
            const float threshDb = baseThresh - compDrive * 19.5f;
            const float effRatio = 1.0f + (maxRatio - 1.0f) * compDrive;
            const float makeupGain = juce::Decibels::decibelsToGain(compDrive * 3.8f);
            const float wetMix = juce::jlimit(0.0f, 1.0f, std::pow(compDrive, 0.72f));
            const float dryMix = 1.0f - wetMix;

            float detector = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
                detector = juce::jmax(detector, std::abs(buffer.getSample(ch, startSample + s)));

            const float coeff = (detector > compEnv) ? attCoeff : relCoeff;
            compEnv += coeff * (detector - compEnv);

            const float envDb = 20.0f * std::log10(compEnv + 1.0e-6f);
            const float over = envDb - threshDb;

            float grDb = 0.0f;
            const float slope = (1.0f / effRatio) - 1.0f;
            if (2.0f * over < -kneeDb)
            {
                grDb = 0.0f;
            }
            else if (2.0f * std::abs(over) <= kneeDb)
            {
                const float x = over + kneeDb * 0.5f;
                grDb = slope * (x * x) / (2.0f * kneeDb);
            }
            else
            {
                grDb = slope * over;
            }

            const float grLin = juce::Decibels::decibelsToGain(grDb);
            maxGrDb = juce::jmax(maxGrDb, -grDb * wetMix);

            for (int ch = 0; ch < numCh; ++ch)
            {
                float *ptr = buffer.getWritePointer(ch) + startSample;
                const float dry = ptr[s];
                const float cmp = dry * grLin * makeupGain;
                ptr[s] = dry * dryMix + cmp * wetMix;
            }
        }

        gainReductionDbAtomic.store(maxGrDb, std::memory_order_relaxed);

        // 3. BUTTER AMOUNT -> 30% Stronger Soft EQ + HEAT Warmth Shelf + SALT Lift
        updateToneFilters(typeIdx, amtClamped, heatExpBlk, salted);

        float *channelPtrs[2] = {nullptr, nullptr};
        for (int ch = 0; ch < numCh && ch < 2; ++ch)
            channelPtrs[ch] = buffer.getWritePointer(ch) + startSample;

        juce::dsp::AudioBlock<float> block(channelPtrs, static_cast<size_t>(numCh), static_cast<size_t>(numSamples));
        juce::dsp::ProcessContextReplacing<float> ctx(block);

        if (amtClamped > 0.001f)
        {
            butterBodyShelf.process(ctx);
            butterSoftMidPeak.process(ctx);
            butterSilkHighShelf.process(ctx);
        }

        if (heatExpBlk > 0.001f)
            heatWarmthShelf.process(ctx);

        if (salted)
            saltPresenceShelf.process(ctx);

        // 4. 4x Oversampled SKILLET HEAT Exponential Saturation + SALTED Subtle Crunch
        auto osBlock = oversampler->processSamplesUp(block);
        const auto osCh = osBlock.getNumChannels();
        const auto osLen = osBlock.getNumSamples();
        const float osSR = static_cast<float>(sr * 4.0);

        const float sagAtt = 1.0f - std::exp(-1.0f / (0.016f * osSR));
        const float sagRel = 1.0f - std::exp(-1.0f / (0.140f * osSR));
        const float sizzleLpCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 3100.0f / osSR);
        const float saltLpCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 1150.0f / osSR);

        float typeDrive = 1.0f;
        float typeBias = 0.11f;
        float asymPos = 1.18f;
        float asymNeg = 0.92f;

        if (typeIdx == static_cast<int>(ButterType::Margarine))
        {
            typeDrive = 0.78f;
            typeBias = 0.03f;
            asymPos = 1.03f;
            asymNeg = 1.00f;
        }
        else if (typeIdx == static_cast<int>(ButterType::GrassFed))
        {
            typeDrive = 1.42f;
            typeBias = 0.20f;
            asymPos = 1.38f;
            asymNeg = 0.82f;
        }

        const float totalDrive = 1.0f + heatExpBlk * typeDrive * 4.2f * (0.82f + 0.23f * amtClamped);
        const float bias = heatExpBlk * typeBias * 1.35f;
        const float satMix = juce::jlimit(0.0f, 1.0f, std::pow(heatExpBlk, 0.78f) * 1.08f);
        const float brownAmt = juce::jlimit(0.0f, 1.0f, (heatExpBlk - 0.42f) / 0.58f);
        const float driveComp = 1.0f / std::pow(totalDrive, 0.54f);
        const float saltCrunchMix = salted ? (0.14f + 0.09f * heatExpBlk) : 0.0f;

        for (size_t ch = 0; ch < osCh && ch < dcBlockers.size(); ++ch)
        {
            auto *data = osBlock.getChannelPointer(ch);
            auto &dc = dcBlockers[ch];
            auto &saltDc = saltDcBlockers[ch];
            auto &env = sagEnv[ch];
            auto &sizLp = sizzleLpState[ch];
            auto &saltLp = saltLpState[ch];

            const float stereoBias = (typeIdx == static_cast<int>(ButterType::GrassFed) && (ch % 2 == 1))
                                         ? (bias * 1.12f)
                                         : bias;

            for (size_t s = 0; s < osLen; ++s)
            {
                const float dry = data[s];
                const float absX = std::abs(dry);
                env += ((absX > env) ? sagAtt : sagRel) * (absX - env);

                const float sag = 1.0f / (1.0f + heatExpBlk * env * 0.85f);
                const float driven = dry * totalDrive * sag;

                float shaped = 0.0f;
                if (driven >= 0.0f)
                    shaped = std::tanh(driven * asymPos + stereoBias) - std::tanh(stereoBias);
                else
                    shaped = std::tanh(driven * asymNeg + stereoBias) - std::tanh(stereoBias);

                shaped = dc.process(shaped * driveComp);

                if (brownAmt > 0.001f)
                {
                    sizLp += sizzleLpCoeff * (dry - sizLp);
                    const float hiBand = dry - sizLp;
                    const float toasted = std::tanh(hiBand * (2.6f + brownAmt * 4.0f)) * 0.26f;
                    shaped += toasted * brownAmt;
                }

                float out = dry * (1.0f - satMix) + shaped * satMix;

                if (salted)
                {
                    saltLp += saltLpCoeff * (out - saltLp);
                    const float hiCrunchBand = out - saltLp;
                    const float drivenSalt = hiCrunchBand * (3.8f + heatExpBlk * 2.2f);
                    const float softEdge = std::tanh(drivenSalt + 0.16f) - std::tanh(0.16f);
                    const float flakyClip = juce::jlimit(-0.42f, 0.42f, drivenSalt * 0.72f);
                    const float crunch = saltDc.process((softEdge * 0.58f + flakyClip * 0.42f) * 0.55f);
                    out += crunch * saltCrunchMix;
                }

                data[s] = out;
            }
        }

        oversampler->processSamplesDown(block);

        // 5. BUTTER AMOUNT -> 30% Stronger 1-Pole Silk Softening Filter + Output Gain + Master Vol (dB)
        float minCutoffHz = 4900.0f;
        if (typeIdx == static_cast<int>(ButterType::Margarine))
            minCutoffHz = 7200.0f;
        else if (typeIdx == static_cast<int>(ButterType::GrassFed))
            minCutoffHz = 3800.0f;

        const float cutoffHz = 20000.0f * std::pow(minCutoffHz / 20000.0f, amtClamped);
        const float lpAlpha = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * juce::jmin(cutoffHz, static_cast<float>(sr * 0.46)) / static_cast<float>(sr));

        float outSumSq = 0.0f;
        for (int s = 0; s < numSamples; ++s)
        {
            const float outGain = smoothedOutGain.getNextValue();
            const float mVol = smoothedMasterVol.getNextValue();

            for (int ch = 0; ch < numCh; ++ch)
            {
                float *ptr = buffer.getWritePointer(ch) + startSample;
                float x = ptr[s];

                if (amtClamped > 0.005f)
                {
                    auto &lp = silkLpState[static_cast<size_t>(ch)];
                    lp += lpAlpha * (x - lp);
                    x = lp;
                }

                x *= outGain;
                if (std::abs(x) > 0.85f)
                    x = std::tanh(x);

                x *= mVol;
                ptr[s] = x;
                outSumSq += x * x;
            }
        }

        const float outRms = std::sqrt(outSumSq / static_cast<float>(numSamples * numCh) + 1.0e-12f);
        outputRmsAtomic.store(outRms, std::memory_order_relaxed);
    }

    double sr = 44100.0;
    int channels = 2;
    int maxBlock = 2048;

    FilterDuplicator butterBodyShelf;
    FilterDuplicator butterSoftMidPeak;
    FilterDuplicator butterSilkHighShelf;
    FilterDuplicator heatWarmthShelf;
    FilterDuplicator saltPresenceShelf;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    std::vector<DCBlocker> dcBlockers;
    std::vector<DCBlocker> saltDcBlockers;
    std::vector<float> silkLpState;
    std::vector<float> sizzleLpState;
    std::vector<float> saltLpState;
    std::vector<float> sagEnv;
    float compEnv = 0.0f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedAmount;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedHeat;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothedInGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothedOutGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMasterVol;

    int lastType = -1;
    float lastAmount = -1.0f;
    float lastHeatExp = -1.0f;
    int lastSalted = -1;

    std::atomic<float> inputRmsAtomic{0.0f};
    std::atomic<float> outputRmsAtomic{0.0f};
    std::atomic<float> gainReductionDbAtomic{0.0f};
};
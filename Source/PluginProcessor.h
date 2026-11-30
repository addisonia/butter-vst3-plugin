#pragma once

#include "ButterDSP.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>

class ButterAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr float kMinTempF = 38.0f;
    static constexpr float kMaxTempF = 300.0f;

    static float tempFToNormalized(float tempF) noexcept
    {
        return juce::jlimit(0.0f, 1.0f, (tempF - kMinTempF) / (kMaxTempF - kMinTempF));
    }

    ButterAudioProcessor();
    ~ButterAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override
    {
#ifdef JucePlugin_Name
        return JucePlugin_Name;
#else
        return "Butter";
#endif
    }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    // Live metering for visual butter animation
    float getOutputRms() const noexcept { return dsp.getOutputRms(); }
    float getGainReductionDb() const noexcept { return dsp.getGainReductionDb(); }

    // Standalone audio file tester (supports up to 15 minutes)
    bool isStandalone() const noexcept { return wrapperType == wrapperType_Standalone; }
    bool loadTestAudioFile(const juce::File &file);
    bool tryAutoLoadLastTestAudio();
    bool hasTestAudioLoaded() const noexcept { return testAudioLoaded.load(); }
    bool isTestAudioPlaying() const noexcept { return testAudioPlaying.load(); }
    void setTestAudioPlaying(bool shouldPlay) noexcept { testAudioPlaying.store(shouldPlay); }
    juce::String getLoadedTestAudioName() const;
    double getTestAudioDurationSeconds() const;
    double getTestAudioPositionNormalized() const;
    void seekTestAudioNormalized(double normPos);

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    static juce::File getTestAudioPrefsFile();

    ButterDSP dsp;
    double currentSampleRate = 44100.0;

    // Standalone loop player state
    mutable juce::SpinLock testAudioLock;
    juce::AudioBuffer<float> testAudioBuffer;
    double testAudioSampleRate = 44100.0;
    double testAudioPlayhead = 0.0;
    juce::String loadedTestAudioName;
    std::atomic<bool> testAudioLoaded{false};
    std::atomic<bool> testAudioPlaying{false};
    bool hasAttemptedAutoLoad = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ButterAudioProcessor)
};
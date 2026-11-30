#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

ButterAudioProcessor::ButterAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ButterAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"butterType", 1}, "Butter Type",
        juce::StringArray{"Margarine", "Standard", "Grass Fed"}, 1));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"amount", 1}, "Butter Amount",
        juce::NormalisableRange<float>(0.0f, 8.0f, 0.05f), 4.0f,
        juce::AudioParameterFloatAttributes().withLabel(" Tbsp")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"heat", 1}, "Skillet Heat",
        juce::NormalisableRange<float>(kMinTempF, kMaxTempF, 1.0f), 110.0f,
        juce::AudioParameterFloatAttributes().withLabel(juce::String::fromUTF8(" \xC2\xB0"
                                                                               "F"))));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"salted", 1}, "Salted", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"inputGain", 1}, "Input Gain",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel(" dB")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"outputGain", 1}, "Output Gain",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel(" dB")));

    juce::NormalisableRange<float> volRange(-48.0f, 6.0f, 0.1f);
    volRange.setSkewForCentre(-6.0f);
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"masterVol", 1}, "Volume",
        volRange, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel(" dB")));

    return {params.begin(), params.end()};
}

juce::File ButterAudioProcessor::getTestAudioPrefsFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("ButterPlugin_last_test_audio.txt");
}

bool ButterAudioProcessor::loadTestAudioFile(const juce::File &file)
{
    if (!file.existsAsFile())
        return false;

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    const int numChannels = juce::jlimit(1, 2, static_cast<int>(reader->numChannels));
    const juce::int64 maxSamples = static_cast<juce::int64>(reader->sampleRate * 900.0); // up to 15 minutes
    const int numSamples = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, maxSamples));

    juce::AudioBuffer<float> tempBuffer(numChannels, numSamples);
    reader->read(&tempBuffer, 0, numSamples, 0, true, numChannels > 1);

    {
        const juce::SpinLock::ScopedLockType lock(testAudioLock);
        testAudioBuffer = std::move(tempBuffer);
        testAudioSampleRate = reader->sampleRate;
        testAudioPlayhead = 0.0;
        loadedTestAudioName = file.getFileName();
    }

    testAudioLoaded.store(true);
    getTestAudioPrefsFile().replaceWithText(file.getFullPathName());
    return true;
}

bool ButterAudioProcessor::tryAutoLoadLastTestAudio()
{
    if (!isStandalone() || hasAttemptedAutoLoad)
        return testAudioLoaded.load();

    hasAttemptedAutoLoad = true;
    const auto prefsFile = getTestAudioPrefsFile();
    if (prefsFile.existsAsFile())
    {
        const auto savedPath = prefsFile.loadFileAsString().trim();
        if (savedPath.isNotEmpty())
            return loadTestAudioFile(juce::File(savedPath));
    }
    return false;
}

juce::String ButterAudioProcessor::getLoadedTestAudioName() const
{
    const juce::SpinLock::ScopedLockType lock(testAudioLock);
    return loadedTestAudioName;
}

double ButterAudioProcessor::getTestAudioDurationSeconds() const
{
    const juce::SpinLock::ScopedLockType lock(testAudioLock);
    if (testAudioBuffer.getNumSamples() <= 0 || testAudioSampleRate <= 0.0)
        return 0.0;
    return static_cast<double>(testAudioBuffer.getNumSamples()) / testAudioSampleRate;
}

double ButterAudioProcessor::getTestAudioPositionNormalized() const
{
    const juce::SpinLock::ScopedLockType lock(testAudioLock);
    if (testAudioBuffer.getNumSamples() <= 0)
        return 0.0;
    return juce::jlimit(0.0, 1.0, testAudioPlayhead / static_cast<double>(testAudioBuffer.getNumSamples()));
}

void ButterAudioProcessor::seekTestAudioNormalized(double normPos)
{
    const juce::SpinLock::ScopedLockType lock(testAudioLock);
    if (testAudioBuffer.getNumSamples() <= 0)
        return;
    testAudioPlayhead = juce::jlimit(0.0, 1.0, normPos) * static_cast<double>(testAudioBuffer.getNumSamples() - 1);
}

bool ButterAudioProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainOut != layouts.getMainInputChannelSet())
        return false;

    return true;
}

void ButterAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    const int numChannels = juce::jmax(1, getTotalNumOutputChannels());
    dsp.prepare(sampleRate, samplesPerBlock, numChannels);
    setLatencySamples(dsp.getLatencySamples());
}

void ButterAudioProcessor::releaseResources()
{
    dsp.reset();
}

void ButterAudioProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    const int numSamps = buffer.getNumSamples();

    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear(ch, 0, numSamps);

    // Standalone Audio Loop Player
    if (isStandalone() && testAudioLoaded.load())
    {
        buffer.clear();
        if (testAudioPlaying.load())
        {
            const juce::SpinLock::ScopedTryLockType lock(testAudioLock);
            if (lock.isLocked() && testAudioBuffer.getNumSamples() > 1)
            {
                const int srcSamples = testAudioBuffer.getNumSamples();
                const int srcChannels = testAudioBuffer.getNumChannels();
                const double ratio = testAudioSampleRate / currentSampleRate;

                for (int s = 0; s < numSamps; ++s)
                {
                    const int idx0 = static_cast<int>(testAudioPlayhead) % srcSamples;
                    const int idx1 = (idx0 + 1) % srcSamples;
                    const float frac = static_cast<float>(testAudioPlayhead - std::floor(testAudioPlayhead));

                    for (int ch = 0; ch < totalOut; ++ch)
                    {
                        const int srcCh = ch % srcChannels;
                        const float y0 = testAudioBuffer.getSample(srcCh, idx0);
                        const float y1 = testAudioBuffer.getSample(srcCh, idx1);
                        buffer.setSample(ch, s, y0 + frac * (y1 - y0));
                    }

                    testAudioPlayhead += ratio;
                    if (testAudioPlayhead >= static_cast<double>(srcSamples))
                        testAudioPlayhead -= static_cast<double>(srcSamples);
                }
            }
        }
    }

    const int typeIdx = static_cast<int>(std::round(apvts.getRawParameterValue("butterType")->load()));
    const float amount = apvts.getRawParameterValue("amount")->load() / 8.0f;
    const float heatF = apvts.getRawParameterValue("heat")->load();
    const float heatNorm = tempFToNormalized(heatF);
    const bool salted = apvts.getRawParameterValue("salted")->load() > 0.5f;
    const float inDb = apvts.getRawParameterValue("inputGain")->load();
    const float outDb = apvts.getRawParameterValue("outputGain")->load();
    const float masterVolDb = apvts.getRawParameterValue("masterVol")->load();

    dsp.process(buffer, typeIdx, amount, heatNorm, salted, inDb, outDb, masterVolDb);
}

juce::AudioProcessorEditor *ButterAudioProcessor::createEditor()
{
    return new ButterAudioProcessorEditor(*this);
}

void ButterAudioProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void ButterAudioProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter()
{
    return new ButterAudioProcessor();
}
#pragma once

#include "PluginProcessor.h"
#include "ButterComponent.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

class ButterLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ButterLookAndFeel();

    static juce::Colour getHeatColor(float normHeat) noexcept;

    void drawLinearSlider(juce::Graphics &g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          const juce::Slider::SliderStyle style, juce::Slider &slider) override;

    void drawRotarySlider(juce::Graphics &g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider &slider) override;

    void drawToggleButton(juce::Graphics &g, juce::ToggleButton &button,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;
};

class ButterAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit ButterAudioProcessorEditor(ButterAudioProcessor &);
    ~ButterAudioProcessorEditor() override;

    void paint(juce::Graphics &) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;
    void updateTypeSelection(int typeIdx);
    void configureMiniIOKnob(juce::Slider &slider, juce::Label &label,
                             const juce::String &title, juce::Colour accent, bool bipolar);
    void drawHeaderTempDial(juce::Graphics &g, juce::Rectangle<float> area) const;
    static juce::String formatTimeMMSS(double seconds);

    ButterAudioProcessor &audioProcessor;
    ButterLookAndFeel butterLookAndFeel;

    // Center Interactive Butter Skillet + Right-Side Mini-Fridge
    ButterSkilletComponent butterSkillet;
    ButterFridgeComponent butterFridge;

    // Primary Controls
    juce::Slider amountSlider, heatSlider;
    juce::Label amountLabel, heatLabel;
    juce::ToggleButton saltedToggle{"SALTED"};

    // Footer Mini I/O + Bottom-Right Volume (dB)
    juce::Slider inputGainSlider, outputGainSlider, masterVolSlider;
    juce::Label inputGainLabel, outputGainLabel, masterVolLabel;

    // Standalone Audio Player Bar (hidden inside DAW VST3)
    juce::TextButton loadAudioButton{"LOAD"};
    juce::TextButton playAudioButton{"PLAY"};
    juce::Slider timelineSlider;
    juce::Label timeReadoutLabel;
    juce::Label audioFileLabel;
    std::unique_ptr<juce::FileChooser> audioFileChooser;
    bool isScrubbingTimeline = false;
    bool updatingTimelineFromTimer = false;

    // Parameter Attachments (MUST remain declared AFTER all UI components)
    std::unique_ptr<juce::ParameterAttachment> typeAtt;
    std::unique_ptr<juce::ParameterAttachment> amountVisualAtt;
    std::unique_ptr<SliderAttachment> amountAtt;
    std::unique_ptr<SliderAttachment> heatAtt;
    std::unique_ptr<ButtonAttachment> saltedAtt;
    std::unique_ptr<SliderAttachment> inputGainAtt;
    std::unique_ptr<SliderAttachment> outputGainAtt;
    std::unique_ptr<SliderAttachment> masterVolAtt;

    int currentButterType = 1;
    float displayTempF = 110.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ButterAudioProcessorEditor)
};
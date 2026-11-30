#include "PluginEditor.h"
#include <cmath>

namespace
{
    const juce::Colour kBgDark(0xff171311);
    const juce::Colour kCardBg(0xff211c19);
    const juce::Colour kCardBorder(0xff38302a);
    const juce::Colour kButterGold(0xfff5c94c);
    const juce::Colour kSaltedCol(0xfff4f5fc); // Crisp icy-white salt color
    const juce::Colour kWarmCream(0xfff4ead5);
    const juce::Colour kMutedCream(0xffa99c8c);
}

//==============================================================================
// ButterLookAndFeel
//==============================================================================
ButterLookAndFeel::ButterLookAndFeel()
{
    setColour(juce::Slider::textBoxTextColourId, kWarmCream);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff1a1613));
    setColour(juce::TextButton::buttonColourId, juce::Colour(0xff27211d));
    setColour(juce::TextButton::buttonOnColourId, kButterGold);
    setColour(juce::TextButton::textColourOffId, juce::Colour(0xffcfc4b4));
    setColour(juce::TextButton::textColourOnId, juce::Colour(0xff1c1610));
}

juce::Colour ButterLookAndFeel::getHeatColor(float normHeat) noexcept
{
    // Smooth progression: Blueish-White -> Yellow -> Orange -> Red (zero purple)
    const float t = juce::jlimit(0.0f, 1.0f, normHeat);
    const juce::Colour cBlueWhite(0xffd2ebff);
    const juce::Colour cYellow(0xfffbe04d);
    const juce::Colour cOrange(0xffff8a1f);
    const juce::Colour cRed(0xffe82214);

    if (t < 0.35f)
        return cBlueWhite.interpolatedWith(cYellow, t / 0.35f);
    if (t < 0.68f)
        return cYellow.interpolatedWith(cOrange, (t - 0.35f) / 0.33f);
    return cOrange.interpolatedWith(cRed, (t - 0.68f) / 0.32f);
}

void ButterLookAndFeel::drawLinearSlider(juce::Graphics &g, int x, int y, int width, int height,
                                         float sliderPos, float, float,
                                         const juce::Slider::SliderStyle, juce::Slider &slider)
{
    const bool isHeat = static_cast<bool>(slider.getProperties().getWithDefault("heatSlider", false));
    const bool isTimeline = static_cast<bool>(slider.getProperties().getWithDefault("timeline", false));

    const float midY = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float left = static_cast<float>(x) + 6.0f;
    const float right = static_cast<float>(x + width) - 6.0f;
    const float pos = juce::jlimit(left, right, sliderPos);
    const float trkH = isTimeline ? 6.0f : 10.0f;
    const float rad = trkH * 0.5f;

    const float normPos = static_cast<float>(slider.valueToProportionOfLength(slider.getValue()));
    const auto solidCol = isHeat ? getHeatColor(normPos)
                                 : (isTimeline ? kButterGold : slider.findColour(juce::Slider::trackColourId));

    // Track background
    g.setColour(juce::Colour(0xff120f0d));
    g.fillRoundedRectangle(left, midY - rad, right - left, trkH, rad);
    g.setColour(juce::Colour(0xff3a312b));
    g.drawRoundedRectangle(left, midY - rad, right - left, trkH, rad, 1.0f);

    // Filled track (Skillet Heat uses one solid color shifting blueish-white -> yellow -> orange -> red)
    if (pos > left)
    {
        if (isHeat || isTimeline)
        {
            g.setColour(solidCol);
        }
        else
        {
            juce::ColourGradient grad(solidCol.darker(0.16f), left, midY,
                                      solidCol.brighter(0.10f), pos, midY, false);
            g.setGradientFill(grad);
        }

        g.fillRoundedRectangle(left, midY - rad, pos - left, trkH, rad);
    }

    if (isTimeline)
    {
        g.setColour(kWarmCream);
        g.fillEllipse(pos - 5.5f, midY - 5.5f, 11.0f, 11.0f);
        g.setColour(kButterGold);
        g.drawEllipse(pos - 5.5f, midY - 5.5f, 11.0f, 11.0f, 1.6f);
    }
    else
    {
        const float thumbW = 16.0f;
        const float thumbH = 22.0f;

        g.setColour(juce::Colour(0x55000000));
        g.fillRoundedRectangle(pos - thumbW * 0.5f + 1.0f, midY - thumbH * 0.5f + 2.0f, thumbW, thumbH, 5.0f);

        g.setColour(kWarmCream);
        g.fillRoundedRectangle(pos - thumbW * 0.5f, midY - thumbH * 0.5f, thumbW, thumbH, 5.0f);

        g.setColour(solidCol);
        g.drawRoundedRectangle(pos - thumbW * 0.5f, midY - thumbH * 0.5f, thumbW, thumbH, 5.0f, 2.0f);

        g.setColour(juce::Colour(0xff3c332c));
        g.drawVerticalLine(static_cast<int>(pos), midY - 5.0f, midY + 5.0f);
    }
}

void ButterLookAndFeel::drawRotarySlider(juce::Graphics &g, int x, int y, int width, int height,
                                         float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                         juce::Slider &slider)
{
    const bool isBipolar = static_cast<bool>(slider.getProperties().getWithDefault("bipolar", true));

    const float radius = juce::jmax(6.0f, static_cast<float>(juce::jmin(width / 2, height / 2)) - 4.0f);
    const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);

    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, radius + 2.5f, radius + 2.5f, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0xff342d27));
    g.strokePath(bgArc, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(juce::Colour(0xff26201c));
    g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
    g.setColour(juce::Colour(0xff493f37));
    g.drawEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.3f);

    float arcStart = rotaryStartAngle;
    if (isBipolar)
    {
        arcStart = rotaryStartAngle + static_cast<float>(slider.valueToProportionOfLength(0.0)) * (rotaryEndAngle - rotaryStartAngle);
    }

    juce::Path valArc;
    valArc.addCentredArc(cx, cy, radius + 2.5f, radius + 2.5f, 0.0f,
                         juce::jmin(arcStart, angle), juce::jmax(arcStart, angle), true);
    g.setColour(accent);
    g.strokePath(valArc, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path ptr;
    ptr.addRoundedRectangle(-1.2f, -radius + 3.0f, 2.4f, radius * 0.58f, 1.0f);
    ptr.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
    g.setColour(kWarmCream);
    g.fillPath(ptr);
}

void ButterLookAndFeel::drawToggleButton(juce::Graphics &g, juce::ToggleButton &button,
                                         bool highlighted, bool)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
    const bool isOn = button.getToggleState();

    // SALTED Toggle Button (brighter white #f4f5fc when active)
    g.setColour(isOn ? (highlighted ? juce::Colours::white : kSaltedCol)
                     : juce::Colour(highlighted ? 0xff2f2823 : 0xff26201c));
    g.fillRoundedRectangle(bounds, 8.0f);

    g.setColour(isOn ? juce::Colours::white : juce::Colour(0xff4a3f37));
    g.drawRoundedRectangle(bounds, 8.0f, 1.3f);

    // Flaky salt crystal icon
    const float iconX = bounds.getX() + 18.0f;
    const float iconY = bounds.getCentreY();
    g.setColour(isOn ? juce::Colour(0xff232638) : juce::Colours::white.withAlpha(0.80f));
    g.fillRect(iconX - 4.5f, iconY - 4.5f, 4.0f, 4.0f);
    g.fillRect(iconX + 1.5f, iconY - 1.5f, 3.5f, 3.5f);
    g.fillRect(iconX - 2.0f, iconY + 1.5f, 3.0f, 3.0f);

    const auto textRect = bounds.withTrimmedLeft(28.0f).withTrimmedRight(6.0f);
    g.setColour(isOn ? juce::Colour(0xff1a1c28) : kWarmCream);
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText(button.getButtonText(),
               textRect.withTrimmedTop(6.0f).withHeight(17.0f),
               juce::Justification::centred);

    g.setColour(isOn ? juce::Colour(0xff434861) : kMutedCream);
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    g.drawText("SUBTLE CRUNCH",
               textRect.withTrimmedTop(24.0f).withHeight(14.0f),
               juce::Justification::centred);
}

//==============================================================================
// ButterAudioProcessorEditor
//==============================================================================
ButterAudioProcessorEditor::ButterAudioProcessorEditor(ButterAudioProcessor &p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setLookAndFeel(&butterLookAndFeel);

    // Center Interactive Skillet + Right-Side Mini-Fridge
    addAndMakeVisible(butterSkillet);
    addAndMakeVisible(butterFridge);

    // Amount Slider (Softer EQ)
    amountSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    amountSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 80, 24);
    amountSlider.setColour(juce::Slider::trackColourId, kButterGold);
    addAndMakeVisible(amountSlider);

    amountLabel.setText("BUTTER AMOUNT   (SOFT EQ)", juce::dontSendNotification);
    amountLabel.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    amountLabel.setColour(juce::Label::textColourId, kWarmCream);
    amountLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(amountLabel);

    // Heat Slider (Actual Skillet Temperature in °F)
    heatSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    heatSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 80, 24);
    heatSlider.getProperties().set("heatSlider", true);
    addAndMakeVisible(heatSlider);

    heatLabel.setText("SKILLET HEAT   (WARMTH, SATURATION & GLUE)", juce::dontSendNotification);
    heatLabel.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    heatLabel.setColour(juce::Label::textColourId, kWarmCream);
    heatLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(heatLabel);

    // Salted Toggle (Subtle Crunch, bright white)
    saltedToggle.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    saltedToggle.setTooltip("Adds a subtle, flaky upper-mid crunch");
    addAndMakeVisible(saltedToggle);

    // Footer Mini I/O + Bottom-Right Volume (dB)
    configureMiniIOKnob(inputGainSlider, inputGainLabel, "IN", juce::Colour(0xff7cb7db), true);
    configureMiniIOKnob(outputGainSlider, outputGainLabel, "OUT", kButterGold, true);
    configureMiniIOKnob(masterVolSlider, masterVolLabel, "VOL", juce::Colour(0xfff4ead5), false);

    // Wire APVTS Attachments
    auto &apvts = audioProcessor.apvts;

    if (auto *typeParam = apvts.getParameter("butterType"))
    {
        typeAtt = std::make_unique<juce::ParameterAttachment>(
            *typeParam,
            [this](float newVal)
            { updateTypeSelection(static_cast<int>(std::round(newVal))); });
        typeAtt->sendInitialUpdate();

        butterFridge.onSelectType = [this](int idx)
        {
            if (typeAtt)
                typeAtt->setValueAsCompleteGesture(static_cast<float>(idx));
        };
    }

    if (auto *amtParam = apvts.getParameter("amount"))
    {
        amountVisualAtt = std::make_unique<juce::ParameterAttachment>(
            *amtParam,
            [this](float newTbsp)
            { butterSkillet.setAmountNormalized(newTbsp / 8.0f); });
        amountVisualAtt->sendInitialUpdate();

        butterSkillet.onAmountGestureBegin = [this]
        {
            if (amountVisualAtt)
                amountVisualAtt->beginGesture();
        };
        butterSkillet.onAmountDragNormalized = [this](float norm)
        {
            if (amountVisualAtt)
                amountVisualAtt->setValueAsPartOfGesture(norm * 8.0f);
        };
        butterSkillet.onAmountGestureEnd = [this]
        {
            if (amountVisualAtt)
                amountVisualAtt->endGesture();
        };
    }

    amountAtt = std::make_unique<SliderAttachment>(apvts, "amount", amountSlider);
    heatAtt = std::make_unique<SliderAttachment>(apvts, "heat", heatSlider);
    saltedAtt = std::make_unique<ButtonAttachment>(apvts, "salted", saltedToggle);
    inputGainAtt = std::make_unique<SliderAttachment>(apvts, "inputGain", inputGainSlider);
    outputGainAtt = std::make_unique<SliderAttachment>(apvts, "outputGain", outputGainSlider);
    masterVolAtt = std::make_unique<SliderAttachment>(apvts, "masterVol", masterVolSlider);

    displayTempF = apvts.getRawParameterValue("heat")->load();

    // Standalone Audio Player Bar (supports up to 15 minutes)
    if (audioProcessor.isStandalone())
    {
        audioProcessor.tryAutoLoadLastTestAudio();

        addAndMakeVisible(loadAudioButton);
        addAndMakeVisible(playAudioButton);
        addAndMakeVisible(timelineSlider);
        addAndMakeVisible(timeReadoutLabel);
        addAndMakeVisible(audioFileLabel);

        playAudioButton.setClickingTogglesState(true);

        timelineSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        timelineSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        timelineSlider.getProperties().set("timeline", true);
        timelineSlider.setRange(0.0, 1.0, 0.0001);
        timelineSlider.onDragStart = [this]
        { isScrubbingTimeline = true; };
        timelineSlider.onDragEnd = [this]
        {
            isScrubbingTimeline = false;
            if (audioProcessor.hasTestAudioLoaded())
                audioProcessor.seekTestAudioNormalized(timelineSlider.getValue());
        };
        timelineSlider.onValueChange = [this]
        {
            if (!updatingTimelineFromTimer && audioProcessor.hasTestAudioLoaded())
            {
                const double pos = timelineSlider.getValue();
                audioProcessor.seekTestAudioNormalized(pos);
                const double dur = audioProcessor.getTestAudioDurationSeconds();
                timeReadoutLabel.setText(formatTimeMMSS(pos * dur) + " / " + formatTimeMMSS(dur),
                                         juce::dontSendNotification);
            }
        };

        timeReadoutLabel.setFont(juce::Font(juce::FontOptions(11.5f)));
        timeReadoutLabel.setColour(juce::Label::textColourId, kWarmCream);
        timeReadoutLabel.setJustificationType(juce::Justification::centredRight);
        timeReadoutLabel.setText("00:00 / 00:00", juce::dontSendNotification);

        audioFileLabel.setFont(juce::Font(juce::FontOptions(11.0f)));
        audioFileLabel.setColour(juce::Label::textColourId, kMutedCream);
        audioFileLabel.setJustificationType(juce::Justification::centredLeft);

        if (audioProcessor.hasTestAudioLoaded())
        {
            const bool playing = audioProcessor.isTestAudioPlaying();
            playAudioButton.setToggleState(playing, juce::dontSendNotification);
            playAudioButton.setButtonText(playing ? "STOP" : "PLAY");
            audioFileLabel.setText("TRACK: " + audioProcessor.getLoadedTestAudioName(), juce::dontSendNotification);
        }
        else
        {
            audioFileLabel.setText("LOAD A .WAV OR .MP3 (UP TO 15 MIN)", juce::dontSendNotification);
        }

        loadAudioButton.onClick = [this]
        {
            audioFileChooser = std::make_unique<juce::FileChooser>(
                "Select Audio File (WAV / MP3 / FLAC / AIFF)",
                juce::File{},
                "*.wav;*.mp3;*.aiff;*.aif;*.flac");

            const auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;

            juce::Component::SafePointer<ButterAudioProcessorEditor> safeThis(this);
            audioFileChooser->launchAsync(flags, [safeThis](const juce::FileChooser &fc)
                                          {
                if (safeThis == nullptr)
                    return;

                const auto file = fc.getResult();
                if (file.existsAsFile())
                {
                    if (safeThis->audioProcessor.loadTestAudioFile (file))
                    {
                        safeThis->audioProcessor.setTestAudioPlaying (true);
                        safeThis->playAudioButton.setToggleState (true, juce::dontSendNotification);
                        safeThis->playAudioButton.setButtonText ("STOP");
                        safeThis->audioFileLabel.setText ("TRACK: " + file.getFileName(), juce::dontSendNotification);
                    }
                    else
                    {
                        safeThis->audioFileLabel.setText ("FAILED TO LOAD AUDIO FILE", juce::dontSendNotification);
                    }
                } });
        };

        playAudioButton.onClick = [this]
        {
            if (!audioProcessor.hasTestAudioLoaded())
            {
                playAudioButton.setToggleState(false, juce::dontSendNotification);
                audioFileLabel.setText("CLICK LOAD FIRST", juce::dontSendNotification);
                return;
            }

            const bool shouldPlay = playAudioButton.getToggleState();
            audioProcessor.setTestAudioPlaying(shouldPlay);
            playAudioButton.setButtonText(shouldPlay ? "STOP" : "PLAY");
        };

        setSize(820, 624);
    }
    else
    {
        setSize(820, 568);
    }

    startTimerHz(30);
}

ButterAudioProcessorEditor::~ButterAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void ButterAudioProcessorEditor::configureMiniIOKnob(juce::Slider &slider, juce::Label &label,
                                                     const juce::String &title, juce::Colour accent, bool bipolar)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    slider.setColour(juce::Slider::rotarySliderFillColourId, accent);
    slider.getProperties().set("bipolar", bipolar);
    addAndMakeVisible(slider);

    label.setText(title, juce::dontSendNotification);
    label.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    label.setColour(juce::Label::textColourId, accent);
    label.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(label);
}

void ButterAudioProcessorEditor::updateTypeSelection(int typeIdx)
{
    currentButterType = juce::jlimit(0, 2, typeIdx);

    juce::Colour accent = kButterGold;
    if (currentButterType == 0)
        accent = juce::Colour(0xff89c789);
    if (currentButterType == 2)
        accent = juce::Colour(0xfff6b91a);

    amountSlider.setColour(juce::Slider::trackColourId, accent);
    butterSkillet.setButterType(currentButterType);
    butterFridge.setSelectedType(currentButterType);
    repaint();
}

juce::String ButterAudioProcessorEditor::formatTimeMMSS(double seconds)
{
    const int total = juce::jmax(0, static_cast<int>(std::floor(seconds)));
    const int mins = total / 60;
    const int secs = total % 60;
    return juce::String(mins).paddedLeft('0', 2) + ":" + juce::String(secs).paddedLeft('0', 2);
}

void ButterAudioProcessorEditor::timerCallback()
{
    const float amtNorm = audioProcessor.apvts.getRawParameterValue("amount")->load() / 8.0f;
    const float heatF = audioProcessor.apvts.getRawParameterValue("heat")->load();
    const float heatNorm = ButterAudioProcessor::tempFToNormalized(heatF);
    const bool salted = audioProcessor.apvts.getRawParameterValue("salted")->load() > 0.5f;

    butterSkillet.setAmountNormalized(amtNorm);
    butterSkillet.setHeatNormalized(heatNorm);
    butterSkillet.setSalted(salted);
    butterSkillet.setAudioActivity(audioProcessor.getOutputRms(), audioProcessor.getGainReductionDb());

    if (std::abs(heatF - displayTempF) > 0.05f)
    {
        displayTempF = heatF;
        repaint(getWidth() - 372, 8, 356, 54);
    }

    if (audioProcessor.isStandalone() && audioProcessor.hasTestAudioLoaded() && !isScrubbingTimeline)
    {
        const double posNorm = audioProcessor.getTestAudioPositionNormalized();
        const double durSec = audioProcessor.getTestAudioDurationSeconds();

        updatingTimelineFromTimer = true;
        timelineSlider.setValue(posNorm, juce::dontSendNotification);
        updatingTimelineFromTimer = false;

        timeReadoutLabel.setText(formatTimeMMSS(posNorm * durSec) + " / " + formatTimeMMSS(durSec),
                                 juce::dontSendNotification);
    }
}

void ButterAudioProcessorEditor::drawHeaderTempDial(juce::Graphics &g, juce::Rectangle<float> area) const
{
    const float heatNorm = ButterAudioProcessor::tempFToNormalized(displayTempF);
    const auto tempCol = ButterLookAndFeel::getHeatColor(heatNorm);

    g.setColour(kCardBg);
    g.fillRoundedRectangle(area, 9.0f);
    g.setColour(kCardBorder);
    g.drawRoundedRectangle(area, 9.0f, 1.1f);

    // 1. Mini Analog Thermometer Dial
    const float dialCx = area.getX() + 28.0f;
    const float dialCy = area.getCentreY() + 3.0f;
    const float dialR = 15.0f;
    const float startA = -juce::MathConstants<float>::pi * 0.78f;
    const float endA = juce::MathConstants<float>::pi * 0.78f;
    const float curA = startA + heatNorm * (endA - startA);

    juce::Path bgArc;
    bgArc.addCentredArc(dialCx, dialCy, dialR, dialR, 0.0f, startA, endA, true);
    g.setColour(juce::Colour(0xff352e29));
    g.strokePath(bgArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path valArc;
    valArc.addCentredArc(dialCx, dialCy, dialR, dialR, 0.0f, startA, curA, true);
    g.setColour(tempCol);
    g.strokePath(valArc, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path needle;
    needle.startNewSubPath(0.0f, 2.0f);
    needle.lineTo(0.0f, -dialR + 2.5f);
    needle.applyTransform(juce::AffineTransform::rotation(curA).translated(dialCx, dialCy));
    g.setColour(kWarmCream);
    g.strokePath(needle, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(tempCol);
    g.fillEllipse(dialCx - 2.6f, dialCy - 2.6f, 5.2f, 5.2f);

    // 2. Exact Skillet Temperature Readout & Stage
    const int tempF = static_cast<int>(std::round(displayTempF));
    juce::String heatState = "CHILLED";
    if (tempF >= 225)
        heatState = "BROWNED";
    else if (tempF >= 145)
        heatState = "MELTED";
    else if (tempF >= 78)
        heatState = "SOFT";

    const auto textArea = area.withTrimmedLeft(52.0f).withTrimmedRight(12.0f);

    g.setColour(tempCol);
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText("SKILLET  " + juce::String(tempF) + juce::String::fromUTF8("\xC2\xB0"
                                                                          "F   |   ") +
                   heatState,
               textArea.withTrimmedTop(5.0f).withHeight(17.0f),
               juce::Justification::centredLeft);

    // 3. Active Butter Type Description Line
    juce::String butterDesc = "STANDARD  -  CREAMERY WARMTH & SOFT EQ";
    juce::Colour descCol = kButterGold;
    if (currentButterType == 0)
    {
        butterDesc = "MARGARINE  -  LIGHT & SILKY SOFT EQ";
        descCol = juce::Colour(0xff89c789);
    }
    else if (currentButterType == 2)
    {
        butterDesc = "GRASS FED  -  PASTURE GOLD LUSH BLOOM";
        descCol = juce::Colour(0xfff6b91a);
    }

    g.setColour(descCol.withAlpha(0.88f));
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText(butterDesc,
               textArea.withTrimmedTop(23.0f).withHeight(15.0f),
               juce::Justification::centredLeft);
}

void ButterAudioProcessorEditor::paint(juce::Graphics &g)
{
    g.fillAll(kBgDark);

    // Top golden accent bar
    g.setColour(kButterGold);
    g.fillRect(0, 0, getWidth(), 4);

    // Header Title & Subtitle
    g.setColour(kWarmCream);
    g.setFont(juce::Font(juce::FontOptions(27.0f, juce::Font::bold)));
    g.drawText("BUTTER", 24, 11, 160, 30, juce::Justification::centredLeft);

    g.setColour(kMutedCream);
    g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
    g.drawText("By FS Audio", 25, 40, 180, 16, juce::Justification::centredLeft);

    // Top-Right Temperature Dial & Reader
    drawHeaderTempDial(g, juce::Rectangle<float>(static_cast<float>(getWidth() - 364),
                                                 12.0f, 340.0f, 44.0f));

    // Main Control Deck Card
    g.setColour(kCardBg);
    g.fillRoundedRectangle(24.0f, 378.0f, static_cast<float>(getWidth() - 48), 122.0f, 10.0f);
    g.setColour(kCardBorder);
    g.drawRoundedRectangle(24.0f, 378.0f, static_cast<float>(getWidth() - 48), 122.0f, 10.0f, 1.0f);

    // Footer Strip
    const int footerY = 514;
    g.setColour(juce::Colour(0xff1c1714));
    g.fillRect(0, footerY, getWidth(), 54);
    g.setColour(kCardBorder);
    g.drawHorizontalLine(footerY, 0.0f, static_cast<float>(getWidth()));

    if (!audioProcessor.isStandalone())
    {
        g.setColour(kMutedCream);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText("4x OVERSAMPLED SATURATION  |  EXPONENTIAL HEAT",
                   24, footerY + 17, 340, 20, juce::Justification::centredLeft);
    }

    // Standalone Tester Bar Background
    if (audioProcessor.isStandalone())
    {
        g.setColour(juce::Colour(0xff14110f));
        g.fillRect(0, 568, getWidth(), getHeight() - 568);
        g.setColour(kCardBorder);
        g.drawHorizontalLine(568, 0.0f, static_cast<float>(getWidth()));
    }
}

void ButterAudioProcessorEditor::resized()
{
    // Middle Showcase: Cast-Iron Butter Skillet (Left) + Mini-Fridge (Right)
    const int fridgeW = 196;
    const int stageY = 68;
    const int stageH = 296;
    const int gap = 14;
    const int skilletW = getWidth() - 48 - fridgeW - gap;

    butterSkillet.setBounds(24, stageY, skilletW, stageH);
    butterFridge.setBounds(24 + skilletW + gap, stageY, fridgeW, stageH);

    // Main Control Deck: Generous spacing between sliders and Salted button
    const int sliderX = 42;
    const int saltedW = 134;
    const int saltedX = getWidth() - 42 - saltedW;
    const int sliderGap = 40;
    const int sliderW = saltedX - sliderX - sliderGap;

    amountLabel.setBounds(sliderX, 390, 260, 16);
    amountSlider.setBounds(sliderX, 408, sliderW, 28);

    heatLabel.setBounds(sliderX, 446, 340, 16);
    heatSlider.setBounds(sliderX, 464, sliderW, 28);

    saltedToggle.setBounds(saltedX, 414, saltedW, 48);

    // Footer Bar: Track Label (Left) + IN / OUT / VOL (dB) on Bottom Right
    const int footerY = 514;
    const int rightPad = 22;

    const int volKnobW = 108;
    const int volLblW = 32;
    const int volX = getWidth() - rightPad - volKnobW;
    const int volLblX = volX - volLblW;

    const int outKnobW = 108;
    const int outLblW = 32;
    const int outX = volLblX - 10 - outKnobW;
    const int outLblX = outX - outLblW;

    const int inKnobW = 108;
    const int inLblW = 24;
    const int inX = outLblX - 10 - inKnobW;
    const int inLblX = inX - inLblW;

    if (audioProcessor.isStandalone())
        audioFileLabel.setBounds(24, footerY + 17, juce::jmax(100, inLblX - 36), 20);

    inputGainLabel.setBounds(inLblX, footerY + 17, inLblW, 20);
    inputGainSlider.setBounds(inX, footerY + 8, inKnobW, 38);

    outputGainLabel.setBounds(outLblX, footerY + 17, outLblW, 20);
    outputGainSlider.setBounds(outX, footerY + 8, outKnobW, 38);

    masterVolLabel.setBounds(volLblX, footerY + 17, volLblW, 20);
    masterVolSlider.setBounds(volX, footerY + 8, volKnobW, 38);

    // Standalone Audio Player Bar
    if (audioProcessor.isStandalone())
    {
        const int barY = 584;
        loadAudioButton.setBounds(24, barY, 72, 26);
        playAudioButton.setBounds(104, barY, 64, 26);
        timelineSlider.setBounds(178, barY, 508, 26);
        timeReadoutLabel.setBounds(694, barY, 102, 26);
    }
}
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include <functional>

//==============================================================================
// Interactive Cast-Iron Skillet & Melting Stick of Butter
//==============================================================================
class ButterSkilletComponent : public juce::Component,
                               private juce::Timer
{
public:
    ButterSkilletComponent()
    {
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        startTimerHz(30);
    }

    ~ButterSkilletComponent() override
    {
        stopTimer();
    }

    void setButterType(int typeIndex) noexcept { butterType = juce::jlimit(0, 2, typeIndex); }
    void setAmountNormalized(float amt) noexcept { targetAmount = juce::jlimit(0.0f, 1.0f, amt); }
    void setHeatNormalized(float heat) noexcept { targetHeat = juce::jlimit(0.0f, 1.0f, heat); }
    void setSalted(bool isSalted) noexcept { salted = isSalted; }

    void setAudioActivity(float rmsLevel, float gainReductionDb) noexcept
    {
        targetRms = juce::jlimit(0.0f, 1.0f, rmsLevel * 2.2f);
        targetGrDb = juce::jlimit(0.0f, 12.0f, gainReductionDb);
    }

    std::function<void()> onAmountGestureBegin;
    std::function<void(float)> onAmountDragNormalized;
    std::function<void()> onAmountGestureEnd;

    void mouseDown(const juce::MouseEvent &e) override
    {
        isDragging = true;
        dragStartX = e.position.x;
        dragStartAmt = targetAmount;
        if (onAmountGestureBegin)
            onAmountGestureBegin();
    }

    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!isDragging)
            return;

        const float dx = e.position.x - dragStartX;
        const float newAmt = juce::jlimit(0.0f, 1.0f, dragStartAmt + dx / 250.0f);
        targetAmount = newAmt;

        if (onAmountDragNormalized)
            onAmountDragNormalized(newAmt);
    }

    void mouseUp(const juce::MouseEvent &) override
    {
        if (isDragging)
        {
            isDragging = false;
            if (onAmountGestureEnd)
                onAmountGestureEnd();
        }
    }

    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &wheel) override
    {
        if (onAmountGestureBegin)
            onAmountGestureBegin();

        const float newAmt = juce::jlimit(0.0f, 1.0f, targetAmount + wheel.deltaY * 0.08f);
        targetAmount = newAmt;

        if (onAmountDragNormalized)
            onAmountDragNormalized(newAmt);

        if (onAmountGestureEnd)
            onAmountGestureEnd();
    }

    void paint(juce::Graphics &g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float w = bounds.getWidth();
        const float h = bounds.getHeight();
        const float cx = w * 0.5f;
        const float cy = h * 0.54f;

        // 1. Dark Cast-Iron Skillet Stage Background
        juce::ColourGradient stageGrad(juce::Colour(0xff231e1b), cx, 0.0f,
                                       juce::Colour(0xff151210), cx, h, false);
        g.setGradientFill(stageGrad);
        g.fillRoundedRectangle(bounds, 12.0f);

        const float panW = w * 0.88f;
        const float panH = h * 0.74f;
        const auto panRect = juce::Rectangle<float>(cx - panW * 0.5f, cy - panH * 0.46f, panW, panH);

        // 2. Heat Burner Glow Under the Skillet (exponential visual glow)
        const float heatExpVis = (std::exp(2.4f * displayHeat) - 1.0f) / (std::exp(2.4f) - 1.0f);
        if (displayHeat > 0.03f)
        {
            const float pulse = 0.92f + 0.08f * std::sin(animPhase * 2.5f);
            const float glowAlpha = juce::jlimit(0.0f, 0.60f, (0.12f * displayHeat + 0.52f * heatExpVis) * pulse);
            const auto hotCol = juce::Colour(0xffff6b1a).interpolatedWith(juce::Colour(0xffff2600), juce::jlimit(0.0f, 1.0f, (displayHeat - 0.52f) / 0.48f));

            juce::ColourGradient heatGlow(hotCol.withAlpha(glowAlpha), cx, cy + 8.0f,
                                          hotCol.withAlpha(0.0f), cx + panW * 0.54f, cy + 8.0f, true);
            g.setGradientFill(heatGlow);
            g.fillEllipse(panRect.expanded(20.0f, 14.0f));
        }

        // Cast-iron pan interior
        juce::ColourGradient panGrad(juce::Colour(0xff2c2623), cx, panRect.getY(),
                                     juce::Colour(0xff191614), cx, panRect.getBottom(), false);
        g.setGradientFill(panGrad);
        g.fillEllipse(panRect);

        const auto rimCol = juce::Colour(0xff473f39).interpolatedWith(juce::Colour(0xffc95a22), heatExpVis * 0.72f);
        g.setColour(rimCol);
        g.drawEllipse(panRect, 2.2f);
        g.setColour(juce::Colour(0x33000000));
        g.drawEllipse(panRect.reduced(4.5f), 2.0f);

        // 3. Butter Palette per Type
        juce::Colour topCol, frontCol, sideCol, puddleCol, puddleEdgeCol, accentCol;
        if (butterType == 0) // Vegan
        {
            topCol = juce::Colour(0xfff9f5e4);
            frontCol = juce::Colour(0xffeae3c5);
            sideCol = juce::Colour(0xffd5cca6);
            puddleCol = juce::Colour(0xfff3ebca);
            puddleEdgeCol = juce::Colour(0xffd2b874);
            accentCol = juce::Colour(0xff89c789);
        }
        else if (butterType == 1) // Standard
        {
            topCol = juce::Colour(0xfffce997);
            frontCol = juce::Colour(0xfff2d268);
            sideCol = juce::Colour(0xffd8b240);
            puddleCol = juce::Colour(0xfff7d458);
            puddleEdgeCol = juce::Colour(0xffc98a1e);
            accentCol = juce::Colour(0xfff2c94c);
        }
        else // Grass Fed
        {
            topCol = juce::Colour(0xffffd54f);
            frontCol = juce::Colour(0xfff3b51e);
            sideCol = juce::Colour(0xffd08d0d);
            puddleCol = juce::Colour(0xfff7b818);
            puddleEdgeCol = juce::Colour(0xffb05f0a);
            accentCol = juce::Colour(0xfff6b91a);
        }

        const float brownFactor = juce::jlimit(0.0f, 1.0f, (displayHeat - 0.68f) / 0.32f);
        puddleCol = puddleCol.interpolatedWith(juce::Colour(0xffc8791a), brownFactor * 0.60f);
        puddleEdgeCol = puddleEdgeCol.interpolatedWith(juce::Colour(0xff7a3b08), brownFactor * 0.75f);

        // 4. Wax-Paper Tablespoon Guide Strip
        const float maxStickW = juce::jmin(300.0f, w * 0.58f);
        const float leftX = cx - maxStickW * 0.5f - 8.0f;
        const float bottomY = cy + 36.0f;

        const float stripW = maxStickW + 32.0f;
        const float stripH = 18.0f;
        const float stripX = leftX - 16.0f;
        const float stripY = cy + 56.0f;

        g.setColour(juce::Colour(0x22fff6df));
        g.fillRoundedRectangle(stripX, stripY, stripW, stripH, 4.0f);

        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        for (int tb = 0; tb <= 8; ++tb)
        {
            const float norm = static_cast<float>(tb) / 8.0f;
            const float tx = leftX + norm * maxStickW;
            const bool active = (norm <= displayAmount + 0.01f);
            g.setColour(active ? accentCol.withAlpha(0.95f) : juce::Colour(0x55d8cfc0));
            g.drawVerticalLine(static_cast<int>(tx), stripY + 2.0f, stripY + 7.0f);

            if (tb % 2 == 0)
            {
                g.drawText(juce::String(tb), static_cast<int>(tx) - 10, static_cast<int>(stripY + 6.0f),
                           20, 12, juce::Justification::centred);
            }
        }

        // Compute stick geometry first so melted butter sits DIRECTLY underneath it
        const float meltProgress = juce::jlimit(0.0f, 1.0f, (displayHeat - 0.08f) / 0.92f);
        const float slump = 1.0f - meltProgress * 0.72f;
        const float grSquash = displayGrDb * 0.45f;
        const float stickW = maxStickW * displayAmount * (1.0f + meltProgress * 0.05f);
        const float stickH = juce::jmax(9.0f, (60.0f * slump) - grSquash);
        const float depthX = 20.0f * (0.55f + 0.45f * slump);
        const float depthY = 20.0f * (0.55f + 0.45f * slump);

        // Actual center of the butter footprint on the pan
        const float butterCenterX = leftX + stickW * 0.5f + depthX * 0.38f;
        const float puddleCy = bottomY - 4.0f;

        // 5. Melted Butter Puddle (anchored UNDER the butter & scaled strictly to butter quantity)
        if (displayAmount > 0.008f && meltProgress > 0.01f)
        {
            const float audioRipple = 1.0f + displayRms * 0.045f;
            const float qtyScale = 0.14f + 0.86f * displayAmount;

            // Hugs the stick width and expands outward proportionally to BOTH butter quantity and melt
            const float puddleRx = (stickW * 0.56f + (8.0f + meltProgress * 58.0f) * qtyScale) * audioRipple;
            const float puddleRy = (8.0f + meltProgress * 44.0f) * qtyScale * audioRipple;

            juce::Path puddlePath;
            constexpr int numLobes = 36;
            for (int i = 0; i <= numLobes; ++i)
            {
                const float theta = (static_cast<float>(i) / static_cast<float>(numLobes)) * juce::MathConstants<float>::twoPi;
                const float organic = 1.0f + 0.065f * std::sin(theta * 3.0f + animPhase * 0.7f) + 0.045f * std::cos(theta * 5.0f - animPhase * 0.9f) + 0.025f * std::sin(theta * 7.0f + animPhase * 1.3f);

                const float px = butterCenterX + std::cos(theta) * puddleRx * organic;
                const float py = puddleCy + std::sin(theta) * puddleRy * organic;

                if (i == 0)
                    puddlePath.startNewSubPath(px, py);
                else
                    puddlePath.lineTo(px, py);
            }
            puddlePath.closeSubPath();

            juce::ColourGradient puddleGrad(puddleCol.withAlpha(0.90f * juce::jmin(1.0f, meltProgress * 1.45f)),
                                            butterCenterX, puddleCy - puddleRy * 0.25f,
                                            puddleEdgeCol.withAlpha(0.76f * meltProgress),
                                            butterCenterX, puddleCy + puddleRy, false);
            g.setGradientFill(puddleGrad);
            g.fillPath(puddlePath);

            // Specular oil sheen
            g.setColour(juce::Colours::white.withAlpha(0.26f * meltProgress));
            g.fillEllipse(butterCenterX - puddleRx * 0.52f, puddleCy - puddleRy * 0.34f,
                          puddleRx * 0.44f, puddleRy * 0.22f);

            // Sizzling Micro-Bubbles localized to the melted butter puddle
            if (displayHeat > 0.40f)
            {
                const float sizzleAlpha = juce::jlimit(0.0f, 1.0f, (displayHeat - 0.40f) / 0.60f);
                const int bubbleCount = juce::jlimit(2, 10, static_cast<int>(std::ceil(displayAmount * 10.0f)));
                for (int b = 0; b < bubbleCount; ++b)
                {
                    const float seed = static_cast<float>(b) * 1.73f;
                    const float life = std::fmod(animPhase * (0.9f + 0.17f * static_cast<float>(b % 4)) + seed, 1.0f);
                    const float ang = seed * 3.1f;
                    const float rad = 0.28f + 0.54f * std::fmod(seed * 0.61f, 1.0f);
                    const float bx = butterCenterX + std::cos(ang) * puddleRx * rad;
                    const float by = puddleCy + std::sin(ang) * puddleRy * rad;
                    const float br = (1.6f + life * 5.2f) * (0.55f + 0.45f * displayHeat) * (0.55f + 0.45f * qtyScale);
                    const float fade = std::sin(life * juce::MathConstants<float>::pi) * sizzleAlpha * 0.68f;

                    g.setColour(juce::Colour(0xfffff7d6).withAlpha(fade));
                    g.drawEllipse(bx - br, by - br * 0.65f, br * 2.0f, br * 1.3f, 1.2f);
                }
            }
        }

        // 6. 3D Stick of Butter
        if (displayAmount > 0.008f)
        {
            const float topY = bottomY - stickH;
            const float cornerR = 4.0f + meltProgress * 13.0f;

            // Soft contact shadow directly under the stick
            g.setColour(juce::Colour(0x55000000));
            g.fillRoundedRectangle(leftX + 4.0f, bottomY - 5.0f, stickW + depthX - 2.0f, 13.0f, 6.5f);

            // Top 3D Face
            juce::Path topFace;
            topFace.startNewSubPath(leftX, topY);
            topFace.lineTo(leftX + depthX, topY - depthY);
            topFace.lineTo(leftX + stickW + depthX, topY - depthY);
            topFace.lineTo(leftX + stickW, topY);
            topFace.closeSubPath();

            juce::ColourGradient topGrad(topCol.brighter(0.08f), leftX, topY - depthY,
                                         topCol, leftX + stickW, topY, false);
            g.setGradientFill(topGrad);
            g.fillPath(topFace);

            // Right 3D Cut Face
            juce::Path rightFace;
            rightFace.startNewSubPath(leftX + stickW, topY);
            rightFace.lineTo(leftX + stickW + depthX, topY - depthY);
            rightFace.lineTo(leftX + stickW + depthX, bottomY - depthY);
            rightFace.lineTo(leftX + stickW, bottomY);
            rightFace.closeSubPath();

            juce::ColourGradient rightGrad(sideCol.brighter(0.05f), leftX + stickW, topY,
                                           sideCol.darker(0.12f), leftX + stickW + depthX, bottomY, false);
            g.setGradientFill(rightGrad);
            g.fillPath(rightFace);

            // Front Face
            juce::ColourGradient frontGrad(frontCol.brighter(0.06f), leftX, topY,
                                           frontCol.darker(0.08f), leftX, bottomY, false);
            g.setGradientFill(frontGrad);
            g.fillRoundedRectangle(leftX, topY, stickW, stickH, juce::jmin(cornerR, stickH * 0.48f));

            // Melted gloss highlight along front-top edge
            g.setColour(juce::Colours::white.withAlpha(0.25f + meltProgress * 0.30f));
            g.drawLine(leftX + 2.5f, topY + 1.0f, leftX + stickW - 2.0f, topY + 1.0f, 1.8f);

            // Tablespoon score notches on top face
            if (slump > 0.35f)
            {
                g.setColour(sideCol.withAlpha(0.35f * slump));
                for (int tb = 1; tb < 8; ++tb)
                {
                    const float notchX = leftX + (static_cast<float>(tb) / 8.0f) * maxStickW;
                    if (notchX < leftX + stickW - 5.0f)
                        g.drawLine(notchX, topY, notchX + depthX * 0.85f, topY - depthY * 0.85f, 1.0f);
                }
            }

            // Flaky Sea Salt Crystals when SALTED is enabled
            if (salted)
            {
                const int crystalCount = juce::jlimit(3, 15, static_cast<int>(std::ceil(displayAmount * 15.0f)));
                for (int c = 0; c < crystalCount; ++c)
                {
                    const float fracX = 0.08f + 0.84f * std::fmod(static_cast<float>(c) * 0.37f + 0.11f, 1.0f);
                    const float fracZ = 0.18f + 0.68f * std::fmod(static_cast<float>(c) * 0.61f + 0.23f, 1.0f);
                    const float sx = leftX + fracX * stickW + fracZ * depthX;
                    const float sy = topY - fracZ * depthY;

                    g.setColour(juce::Colours::white.withAlpha(0.92f));
                    g.fillRect(sx - 1.5f, sy - 1.5f, 3.0f, 3.0f);
                    g.setColour(juce::Colour(0x66c4bca6));
                    g.drawRect(sx - 1.5f, sy - 1.5f, 3.0f, 3.0f, 0.7f);
                }
            }

            // 7. Rising Steam Wisps centered over the actual butter footprint
            if (displayHeat > 0.48f)
            {
                const float steamStrength = juce::jlimit(0.0f, 1.0f, (displayHeat - 0.48f) / 0.52f) * (0.35f + 0.65f * displayAmount);
                const int wispCount = juce::jlimit(1, 5, static_cast<int>(std::ceil(displayAmount * 5.0f)));
                for (int i = 0; i < wispCount; ++i)
                {
                    const float frac = (wispCount == 1) ? 0.5f : (static_cast<float>(i) / static_cast<float>(wispCount - 1));
                    const float phase = std::fmod(animPhase * 0.44f + static_cast<float>(i) * 0.23f, 1.0f);
                    const float baseX = leftX + depthX * 0.35f + frac * stickW;
                    const float baseY = topY - 4.0f - phase * 72.0f;
                    const float alpha = std::sin(phase * juce::MathConstants<float>::pi) * 0.30f * steamStrength;

                    juce::Path wisp;
                    wisp.startNewSubPath(baseX, baseY + 24.0f);
                    wisp.cubicTo(baseX - 9.0f * std::sin(animPhase + static_cast<float>(i)), baseY + 12.0f,
                                 baseX + 9.0f * std::cos(animPhase + static_cast<float>(i)), baseY + 2.0f,
                                 baseX, baseY - 12.0f);

                    g.setColour(juce::Colour(0xfffff8e6).withAlpha(alpha));
                    g.strokePath(wisp, juce::PathStrokeType(2.1f, juce::PathStrokeType::curved,
                                                            juce::PathStrokeType::rounded));
                }
            }
        }
        else
        {
            g.setColour(juce::Colour(0x55fff0cc));
            g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
            g.drawText("DRAG HERE OR SLIDE AMOUNT TO SLAP ON BUTTER",
                       static_cast<int>(cx - 185.0f), static_cast<int>(cy - 10.0f),
                       370, 24, juce::Justification::centred);
        }

        // Bottom-Left Amount Readout / Drag Hint (no glue meter)
        g.setColour(juce::Colour(0x99bfb3a4));
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        g.drawText(juce::String(displayAmount * 8.0f, 1) + " TBSP   |   DRAG BUTTER TO SLICE",
                   16, static_cast<int>(h) - 24, 290, 16, juce::Justification::centredLeft);

        // Outer Frame Border
        g.setColour(juce::Colour(0xff3c342e));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, 1.2f);
    }

private:
    void timerCallback() override
    {
        animPhase += 0.085f;
        if (animPhase > 10000.0f)
            animPhase = 0.0f;

        displayAmount += (targetAmount - displayAmount) * 0.28f;
        displayHeat += (targetHeat - displayHeat) * 0.22f;
        displayRms += (targetRms - displayRms) * 0.30f;
        displayGrDb += (targetGrDb - displayGrDb) * 0.32f;

        repaint();
    }

    int butterType = 1;
    bool salted = false;
    float targetAmount = 0.5f;
    float targetHeat = 0.35f;
    float targetRms = 0.0f;
    float targetGrDb = 0.0f;

    float displayAmount = 0.5f;
    float displayHeat = 0.35f;
    float displayRms = 0.0f;
    float displayGrDb = 0.0f;
    float animPhase = 0.0f;

    bool isDragging = false;
    float dragStartX = 0.0f;
    float dragStartAmt = 0.5f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ButterSkilletComponent)
};

//==============================================================================
// Right-Side Retro Mini-Fridge Holding the 3 Butter Types
//==============================================================================
class ButterFridgeComponent : public juce::Component
{
public:
    ButterFridgeComponent()
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setSelectedType(int typeIndex) noexcept
    {
        const int clamped = juce::jlimit(0, 2, typeIndex);
        if (selectedType != clamped)
        {
            selectedType = clamped;
            repaint();
        }
    }

    std::function<void(int)> onSelectType;

    void mouseMove(const juce::MouseEvent &e) override
    {
        const int hIdx = hitTestShelf(e.position);
        if (hoveredType != hIdx)
        {
            hoveredType = hIdx;
            repaint();
        }
    }

    void mouseExit(const juce::MouseEvent &) override
    {
        if (hoveredType != -1)
        {
            hoveredType = -1;
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent &e) override
    {
        const int idx = hitTestShelf(e.position);
        if (idx >= 0)
        {
            selectedType = idx;
            repaint();
            if (onSelectType)
                onSelectType(idx);
        }
    }

    void paint(juce::Graphics &g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float w = bounds.getWidth();
        const float h = bounds.getHeight();

        // 1. Retro Mini-Fridge Outer Shell
        juce::ColourGradient shellGrad(juce::Colour(0xff34393f), 0.0f, 0.0f,
                                       juce::Colour(0xff202428), w, h, false);
        g.setGradientFill(shellGrad);
        g.fillRoundedRectangle(bounds, 13.0f);

        // Chrome exterior bevel
        g.setColour(juce::Colour(0xff6b747d));
        g.drawRoundedRectangle(bounds.reduced(0.8f), 13.0f, 1.5f);

        // Mini-Fridge Header Plate
        g.setColour(juce::Colour(0xffcfd8e0));
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        g.drawText("BUTTER FRIDGE", 12, 7, static_cast<int>(w) - 24, 16, juce::Justification::centred);

        // Retro Chrome Door Handle on Left Rim
        g.setColour(juce::Colour(0xff9da8b2));
        g.fillRoundedRectangle(4.0f, 44.0f, 4.5f, 48.0f, 2.2f);
        g.setColour(juce::Colour(0x55ffffff));
        g.fillRoundedRectangle(5.0f, 46.0f, 1.5f, 44.0f, 1.0f);

        // 2. Chilled Interior Cavity (cool icy top LED light)
        const auto interior = getInteriorRect();
        juce::ColourGradient coldLight(juce::Colour(0xff2c3f4d), interior.getCentreX(), interior.getY(),
                                       juce::Colour(0xff141c22), interior.getCentreX(), interior.getBottom(), false);
        g.setGradientFill(coldLight);
        g.fillRoundedRectangle(interior, 8.0f);

        // Top interior LED strip glow
        juce::ColourGradient ledGlow(juce::Colour(0x66bfeaff), interior.getCentreX(), interior.getY() + 2.0f,
                                     juce::Colour(0x00bfeaff), interior.getCentreX(), interior.getY() + 36.0f, false);
        g.setGradientFill(ledGlow);
        g.fillRoundedRectangle(interior.withHeight(38.0f), 8.0f);

        g.setColour(juce::Colour(0xffcdeeff));
        g.fillRoundedRectangle(interior.getCentreX() - 28.0f, interior.getY() + 3.0f, 56.0f, 3.0f, 1.5f);

        // Rubber Door Gasket Outline
        g.setColour(juce::Colour(0xff495560));
        g.drawRoundedRectangle(interior, 8.0f, 1.3f);

        // 3. Three Glass Shelves with Clickable Butter Blocks
        struct FridgeItem
        {
            const char *name;
            const char *subtitle;
            juce::Colour blockCol;
            juce::Colour foilCol;
            juce::Colour accentCol;
        };

        const std::array<FridgeItem, 3> items{{{"VEGAN", "CLEAN SILK", juce::Colour(0xfff6f2de), juce::Colour(0xff74b574), juce::Colour(0xff89c789)},
                                               {"STANDARD", "CREAMERY", juce::Colour(0xfffce68b), juce::Colour(0xff4d88c4), juce::Colour(0xfff2c94c)},
                                               {"GRASS FED", "LUSH GOLD", juce::Colour(0xffffcb3c), juce::Colour(0xffc98916), juce::Colour(0xfff6b91a)}}};

        for (int i = 0; i < 3; ++i)
        {
            const auto shelfRect = getShelfRect(i);
            const bool isSelected = (selectedType == i);
            const bool isHovered = (hoveredType == i);
            const auto &item = items[static_cast<size_t>(i)];

            // Active or hovered shelf highlight
            if (isSelected || isHovered)
            {
                g.setColour(isSelected ? item.accentCol.withAlpha(0.20f)
                                       : juce::Colour(0x18d8f0ff));
                g.fillRoundedRectangle(shelfRect.reduced(2.0f), 6.0f);
            }

            if (isSelected)
            {
                g.setColour(item.accentCol.withAlpha(0.85f));
                g.drawRoundedRectangle(shelfRect.reduced(2.0f), 6.0f, 1.5f);
            }

            // Glass shelf ledge at bottom of slot
            const float ledgeY = shelfRect.getBottom() - 6.0f;
            g.setColour(juce::Colour(0x55a8d6eb));
            g.fillRoundedRectangle(shelfRect.getX() + 4.0f, ledgeY, shelfRect.getWidth() - 8.0f, 3.2f, 1.5f);
            g.setColour(juce::Colour(0x88e6f7ff));
            g.drawHorizontalLine(static_cast<int>(ledgeY), shelfRect.getX() + 5.0f, shelfRect.getRight() - 5.0f);

            // Mini 3D Butter Stick / Foil Block sitting on the shelf
            const float liftY = isSelected ? -2.5f : (isHovered ? -1.0f : 0.0f);
            const float blockW = shelfRect.getWidth() * 0.62f;
            const float blockH = 24.0f;
            const float blockX = shelfRect.getCentreX() - blockW * 0.5f - 3.0f;
            const float blockY = ledgeY - blockH - 18.0f + liftY;
            const float dx = 7.0f;
            const float dy = 6.0f;

            // Shadow on glass shelf
            g.setColour(juce::Colour(0x55000000));
            g.fillEllipse(blockX + 4.0f, ledgeY - 21.0f, blockW + 2.0f, 5.0f);

            // Top face
            juce::Path topP;
            topP.startNewSubPath(blockX, blockY);
            topP.lineTo(blockX + dx, blockY - dy);
            topP.lineTo(blockX + blockW + dx, blockY - dy);
            topP.lineTo(blockX + blockW, blockY);
            topP.closeSubPath();
            g.setColour(item.blockCol.brighter(0.10f));
            g.fillPath(topP);

            // Right face
            juce::Path sideP;
            sideP.startNewSubPath(blockX + blockW, blockY);
            sideP.lineTo(blockX + blockW + dx, blockY - dy);
            sideP.lineTo(blockX + blockW + dx, blockY + blockH - dy);
            sideP.lineTo(blockX + blockW, blockY + blockH);
            sideP.closeSubPath();
            g.setColour(item.blockCol.darker(0.20f));
            g.fillPath(sideP);

            // Front face
            g.setColour(item.blockCol);
            g.fillRoundedRectangle(blockX, blockY, blockW, blockH, 2.5f);

            // Wrapper paper band around center of butter block
            const float bandW = blockW * 0.52f;
            const float bandX = blockX + (blockW - bandW) * 0.5f;
            g.setColour(item.foilCol);
            g.fillRect(bandX, blockY, bandW, blockH);

            juce::Path topBand;
            topBand.startNewSubPath(bandX, blockY);
            topBand.lineTo(bandX + dx, blockY - dy);
            topBand.lineTo(bandX + bandW + dx, blockY - dy);
            topBand.lineTo(bandX + bandW, blockY);
            topBand.closeSubPath();
            g.setColour(item.foilCol.brighter(0.16f));
            g.fillPath(topBand);

            // Small white center stripe on wrapper
            g.setColour(juce::Colour(0xddffffff));
            g.fillRect(bandX + 5.0f, blockY + blockH * 0.5f - 1.2f, bandW - 10.0f, 2.4f);

            // Shelf Label & Short Spec
            g.setColour(isSelected ? item.accentCol : juce::Colour(0xffdde6ee));
            g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
            g.drawText(item.name,
                       static_cast<int>(shelfRect.getX()) + 4,
                       static_cast<int>(ledgeY - 19.0f),
                       static_cast<int>(shelfRect.getWidth()) - 8,
                       15,
                       juce::Justification::centred);

            // Tiny status dot in top-right corner of selected shelf
            if (isSelected)
            {
                g.setColour(item.accentCol);
                g.fillEllipse(shelfRect.getRight() - 14.0f, shelfRect.getY() + 7.0f, 6.5f, 6.5f);
            }
        }
    }

private:
    juce::Rectangle<float> getInteriorRect() const noexcept
    {
        return getLocalBounds().toFloat().withTrimmedTop(26.0f).withTrimmedLeft(14.0f).withTrimmedRight(10.0f).withTrimmedBottom(10.0f);
    }

    juce::Rectangle<float> getShelfRect(int index) const noexcept
    {
        const auto inner = getInteriorRect().reduced(5.0f, 8.0f);
        const float slotH = inner.getHeight() / 3.0f;
        return juce::Rectangle<float>(inner.getX(),
                                      inner.getY() + static_cast<float>(index) * slotH,
                                      inner.getWidth(),
                                      slotH);
    }

    int hitTestShelf(juce::Point<float> pt) const noexcept
    {
        for (int i = 0; i < 3; ++i)
            if (getShelfRect(i).contains(pt))
                return i;
        return -1;
    }

    int selectedType = 1;
    int hoveredType = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ButterFridgeComponent)
};
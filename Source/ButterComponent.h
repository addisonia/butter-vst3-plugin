#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include <functional>

//==============================================================================
// Interactive Cast-Iron Skillet & Organic Melting Butter (15% Compact Visuals)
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
        const float newAmt = juce::jlimit(0.0f, 1.0f, dragStartAmt + dx / 220.0f);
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
        constexpr float kVisScale = 0.85f; // Shrinks ONLY the skillet & butter graphic by 15%

        const auto bounds = getLocalBounds().toFloat();
        const float w = bounds.getWidth();
        const float h = bounds.getHeight();
        const float cx = w * 0.5f;
        const float cy = h * 0.53f;

        // 1. Dark Stage Background
        juce::ColourGradient stageGrad(juce::Colour(0xff231e1b), cx, 0.0f,
                                       juce::Colour(0xff151210), cx, h, false);
        g.setGradientFill(stageGrad);
        g.fillRoundedRectangle(bounds, 12.0f);

        // 15% smaller cast-iron skillet centered in stage
        const float panW = w * 0.88f * kVisScale;
        const float panH = h * 0.76f * kVisScale;
        const auto panRect = juce::Rectangle<float>(cx - panW * 0.5f, cy - panH * 0.48f, panW, panH);

        // 2. Heat Burner Glow Under the Skillet
        const float heatExpVis = (std::exp(2.4f * displayHeat) - 1.0f) / (std::exp(2.4f) - 1.0f);
        if (displayHeat > 0.03f)
        {
            const float pulse = 0.92f + 0.08f * std::sin(animPhase * 2.5f);
            const float glowAlpha = juce::jlimit(0.0f, 0.58f, (0.10f * displayHeat + 0.52f * heatExpVis) * pulse);
            const auto hotCol = juce::Colour(0xffff6b1a).interpolatedWith(juce::Colour(0xffff2200), juce::jlimit(0.0f, 1.0f, (displayHeat - 0.50f) / 0.50f));

            juce::ColourGradient heatGlow(hotCol.withAlpha(glowAlpha), cx, cy + 5.0f,
                                          hotCol.withAlpha(0.0f), cx + panW * 0.55f, cy + 5.0f, true);
            g.setGradientFill(heatGlow);
            g.fillEllipse(panRect.expanded(16.0f, 12.0f));
        }

        // Cast-iron pan interior
        juce::ColourGradient panGrad(juce::Colour(0xff2c2623), cx, panRect.getY(),
                                     juce::Colour(0xff191614), cx, panRect.getBottom(), false);
        g.setGradientFill(panGrad);
        g.fillEllipse(panRect);

        const auto rimCol = juce::Colour(0xff473f39).interpolatedWith(juce::Colour(0xffc95a22), heatExpVis * 0.72f);
        g.setColour(rimCol);
        g.drawEllipse(panRect, 2.0f);
        g.setColour(juce::Colour(0x33000000));
        g.drawEllipse(panRect.reduced(4.0f), 1.8f);

        // 3. Butter Palette per Type (Margarine / Standard / Grass Fed)
        juce::Colour topCol, frontCol, sideCol, puddleCol, puddleEdgeCol;
        if (butterType == 0) // Margarine
        {
            topCol = juce::Colour(0xfff9f5e4);
            frontCol = juce::Colour(0xffeae3c5);
            sideCol = juce::Colour(0xffd5cca6);
            puddleCol = juce::Colour(0xfff3ebca);
            puddleEdgeCol = juce::Colour(0xffd2b874);
        }
        else if (butterType == 1) // Standard
        {
            topCol = juce::Colour(0xfffce997);
            frontCol = juce::Colour(0xfff2d268);
            sideCol = juce::Colour(0xffd8b240);
            puddleCol = juce::Colour(0xfff7d458);
            puddleEdgeCol = juce::Colour(0xffc98a1e);
        }
        else // Grass Fed
        {
            topCol = juce::Colour(0xffffd54f);
            frontCol = juce::Colour(0xfff3b51e);
            sideCol = juce::Colour(0xffd08d0d);
            puddleCol = juce::Colour(0xfff7b818);
            puddleEdgeCol = juce::Colour(0xffb05f0a);
        }

        const float brownFactor = juce::jlimit(0.0f, 1.0f, (displayHeat - 0.68f) / 0.32f);
        puddleCol = puddleCol.interpolatedWith(juce::Colour(0xffc8791a), brownFactor * 0.62f);
        puddleEdgeCol = puddleEdgeCol.interpolatedWith(juce::Colour(0xff7a3b08), brownFactor * 0.78f);

        // 4. Unified Geometry (15% smaller butter & puddle anchored under the butter)
        const float maxStickW = juce::jmin(296.0f, w * 0.58f) * kVisScale;
        const float leftX = cx - maxStickW * 0.5f - 6.0f * kVisScale;
        const float bottomY = cy + 28.0f * kVisScale;

        const float melt = juce::jlimit(0.0f, 1.0f, (displayHeat - 0.08f) / 0.92f);
        const float meltSmooth = melt * melt * (3.0f - 2.0f * melt);
        const float qtyScale = 0.14f + 0.86f * displayAmount;
        const float grSquash = displayGrDb * 0.34f * kVisScale;

        // Solid butter melts away completely to 0% before max heat (pure liquid at max heat!)
        const float solidPresence = juce::jlimit(0.0f, 1.0f, 1.0f - juce::jlimit(0.0f, 1.0f, (displayHeat - 0.62f) / 0.28f));
        const float solidAlpha = solidPresence * solidPresence * (3.0f - 2.0f * solidPresence);

        const float baseStickW = maxStickW * displayAmount;
        // Shrinks slightly as the last pat dissolves into the liquid pool
        const float dissolveW = 0.58f + 0.42f * solidPresence;
        const float stickW = (baseStickW + meltSmooth * (10.0f * kVisScale * qtyScale)) * dissolveW;
        const float stickLeftX = leftX + (baseStickW - stickW) * 0.5f;

        const float slump = 1.0f - meltSmooth * 0.85f;
        const float stickH = juce::jmax(5.0f, (58.0f * kVisScale * slump) - grSquash) * (0.25f + 0.75f * solidPresence);
        const float depthX = 20.0f * kVisScale * (0.25f + 0.75f * (1.0f - meltSmooth * 0.80f));
        const float depthY = 19.0f * kVisScale * (0.20f + 0.80f * (1.0f - meltSmooth * 0.84f));

        // Center of the butter footprint on the pan
        const float butterCenterX = leftX + baseStickW * 0.5f + depthX * 0.36f;
        const float puddleCy = bottomY - 2.0f * kVisScale;

        // Smooth, rounder puddle radii
        const float audioRipple = 1.0f + displayRms * 0.045f;
        const float puddleRx = (baseStickW * 0.52f + (10.0f + melt * 54.0f) * kVisScale * qtyScale) * audioRipple;
        const float puddleRy = (14.0f + melt * 48.0f) * kVisScale * qtyScale * audioRipple;

        // 5. Smooth, Round-Edged Melted Butter Liquid Pool
        if (displayAmount > 0.008f && melt > 0.01f)
        {
            constexpr int numPts = 24;
            std::array<juce::Point<float>, numPts> pts;

            for (int i = 0; i < numPts; ++i)
            {
                const float theta = (static_cast<float>(i) / static_cast<float>(numPts)) * juce::MathConstants<float>::twoPi;

                // Gentle, low-frequency smooth rounding (no spiky lobes)
                const float softSwell = 1.0f + 0.038f * std::sin(theta * 2.0f + animPhase * 0.55f) + 0.028f * std::cos(theta * 3.0f - animPhase * 0.70f);

                // Superellipse-like gentle rounding on the left/right shoulders
                const float c = std::cos(theta);
                const float s = std::sin(theta);
                const float px = butterCenterX + c * puddleRx * softSwell;
                const float py = puddleCy + s * puddleRy * softSwell;
                pts[static_cast<size_t>(i)] = {px, py};
            }

            // Build C1-continuous closed quadratic spline for silky, rounded liquid edges
            juce::Path puddlePath;
            const auto startMid = (pts[numPts - 1] + pts[0]) * 0.5f;
            puddlePath.startNewSubPath(startMid);
            for (int i = 0; i < numPts; ++i)
            {
                const auto &curr = pts[static_cast<size_t>(i)];
                const auto &next = pts[static_cast<size_t>((i + 1) % numPts)];
                const auto mid = (curr + next) * 0.5f;
                puddlePath.quadraticTo(curr.x, curr.y, mid.x, mid.y);
            }
            puddlePath.closeSubPath();

            // Rich liquid butter fill
            juce::ColourGradient puddleGrad(puddleCol.withAlpha(0.94f * juce::jmin(1.0f, melt * 1.60f)),
                                            butterCenterX, puddleCy - puddleRy * 0.30f,
                                            puddleEdgeCol.withAlpha(0.82f * melt),
                                            butterCenterX, puddleCy + puddleRy, false);
            g.setGradientFill(puddleGrad);
            g.fillPath(puddlePath);

            // Soft luminous butter heart in center of liquid pool
            const float innerRx = puddleRx * 0.68f;
            const float innerRy = puddleRy * 0.65f;
            juce::ColourGradient innerPool(topCol.interpolatedWith(puddleCol, 0.52f).withAlpha(0.52f * melt),
                                           butterCenterX - innerRx * 0.12f, puddleCy - innerRy * 0.18f,
                                           puddleCol.withAlpha(0.0f),
                                           butterCenterX + innerRx, puddleCy, true);
            g.setGradientFill(innerPool);
            g.fillEllipse(butterCenterX - innerRx, puddleCy - innerRy, innerRx * 2.0f, innerRy * 2.0f);

            // Glossy rounded liquid specular highlight
            g.setColour(juce::Colours::white.withAlpha(0.30f * melt));
            g.fillEllipse(butterCenterX - puddleRx * 0.48f, puddleCy - puddleRy * 0.38f,
                          puddleRx * 0.42f, puddleRy * 0.22f);

            // Sizzling micro-bubbles localized to the melted liquid
            if (displayHeat > 0.38f)
            {
                const float sizzleAlpha = juce::jlimit(0.0f, 1.0f, (displayHeat - 0.38f) / 0.62f);
                const int bubbleCount = juce::jlimit(2, 10, static_cast<int>(std::ceil(displayAmount * 10.0f)));
                for (int b = 0; b < bubbleCount; ++b)
                {
                    const float seed = static_cast<float>(b) * 1.73f;
                    const float life = std::fmod(animPhase * (0.9f + 0.17f * static_cast<float>(b % 4)) + seed, 1.0f);
                    const float ang = seed * 3.1f;
                    const float rad = 0.24f + 0.54f * std::fmod(seed * 0.61f, 1.0f);
                    const float bx = butterCenterX + std::cos(ang) * puddleRx * rad;
                    const float by = puddleCy + std::sin(ang) * puddleRy * rad;
                    const float br = (1.4f + life * 4.4f) * (0.55f + 0.45f * displayHeat) * (0.55f + 0.45f * qtyScale);
                    const float fade = std::sin(life * juce::MathConstants<float>::pi) * sizzleAlpha * 0.68f;

                    g.setColour(juce::Colour(0xfffff7d6).withAlpha(fade));
                    g.drawEllipse(bx - br, by - br * 0.72f, br * 2.0f, br * 1.44f, 1.1f);
                }
            }
        }

        // 6. Solid / Softening Stick of Butter (completely disappears at max heat -> 100% liquid!)
        if (displayAmount > 0.008f && solidAlpha > 0.01f)
        {
            const float topY = bottomY - stickH;
            const float creaseFade = juce::jlimit(0.0f, 1.0f, 1.0f - meltSmooth * 1.25f) * solidAlpha;
            const float cornerSoft = juce::jmin(stickW * 0.40f, stickH * 0.46f, 2.0f + meltSmooth * 18.0f);
            const float baseFlare = meltSmooth * juce::jmin(14.0f * kVisScale, stickW * 0.18f + 4.0f);
            const float crownSag = meltSmooth * juce::jmin(6.5f * kVisScale, stickH * 0.28f);

            // Soft contact shadow ONLY when cold/firm
            if (creaseFade > 0.02f)
            {
                g.setColour(juce::Colour(0xff000000).withAlpha(0.36f * creaseFade * creaseFade));
                g.fillRoundedRectangle(stickLeftX + 3.0f, bottomY - 4.0f, stickW + depthX - 2.0f, 9.5f, 4.7f);
            }

            const float bx0 = stickLeftX - baseFlare * 0.45f;
            const float bx1 = stickLeftX + stickW + baseFlare * 0.35f;
            const float sx1 = stickLeftX + stickW + depthX + baseFlare * 0.25f;
            const float by = bottomY;
            const float ty = topY;
            const float bty = topY - depthY;

            juce::Path butterBody;
            butterBody.startNewSubPath(bx0, by - 2.0f);

            butterBody.cubicTo(bx0 - baseFlare * 0.15f, by - stickH * 0.45f,
                               stickLeftX + cornerSoft * 0.15f, ty + cornerSoft * 0.35f,
                               stickLeftX + depthX * (0.28f + 0.72f * (1.0f - meltSmooth * 0.4f)),
                               ty - depthY * (1.0f - meltSmooth * 0.18f) + crownSag * 0.4f);

            const float midBackX = stickLeftX + depthX + stickW * 0.5f;
            const float midBackY = bty + crownSag * 1.15f + meltSmooth * 1.2f * std::sin(animPhase * 0.8f);
            butterBody.quadraticTo(midBackX, midBackY,
                                   stickLeftX + stickW + depthX - cornerSoft * 0.45f,
                                   bty + crownSag * 0.5f);

            butterBody.cubicTo(stickLeftX + stickW + depthX + cornerSoft * 0.08f,
                               bty + depthY * 0.35f + cornerSoft * 0.4f,
                               sx1, by - depthY * 0.70f,
                               sx1 - depthX * (0.15f * meltSmooth), by - depthY * (1.0f - meltSmooth * 0.65f));

            butterBody.quadraticTo(stickLeftX + stickW + depthX * 0.55f + baseFlare * 0.30f, by + meltSmooth * 2.2f,
                                   bx1, by + meltSmooth * 1.5f);

            const int bottomSegs = 6;
            for (int i = bottomSegs - 1; i >= 0; --i)
            {
                const float t0 = static_cast<float>(i + 1) / static_cast<float>(bottomSegs);
                const float t1 = static_cast<float>(i) / static_cast<float>(bottomSegs);
                const float tMid = 0.5f * (t0 + t1);
                const float xMid = bx0 + tMid * (bx1 - bx0);
                const float xEnd = bx0 + t1 * (bx1 - bx0);
                const float drip = meltSmooth * (2.2f + 2.0f * std::sin(tMid * 10.5f + animPhase * 0.7f));
                butterBody.quadraticTo(xMid, by + drip, xEnd, by + meltSmooth * 0.7f);
            }
            butterBody.closeSubPath();

            const auto bodyTopCol = topCol.interpolatedWith(puddleCol.brighter(0.14f), meltSmooth * 0.62f).withAlpha(solidAlpha);
            const auto bodyBotCol = frontCol.interpolatedWith(puddleCol, meltSmooth * 0.90f).withAlpha(solidAlpha);

            juce::ColourGradient bodyGrad(bodyTopCol, butterCenterX, bty,
                                          bodyBotCol, butterCenterX, by + 3.0f, false);
            g.setGradientFill(bodyGrad);
            g.fillPath(butterBody);

            // Clipped internal 3D shading (zero detached box outlines)
            {
                juce::Graphics::ScopedSaveState clipGuard(g);
                g.reduceClipRegion(butterBody);

                if (creaseFade > 0.02f)
                {
                    juce::ColourGradient frontGrad(frontCol.brighter(0.04f).withAlpha(creaseFade), stickLeftX, ty,
                                                   frontCol.darker(0.09f).withAlpha(creaseFade), stickLeftX, by, false);
                    g.setGradientFill(frontGrad);
                    g.fillRect(bx0 - 4.0f, ty + crownSag * 0.35f, (bx1 - bx0) + 6.0f, by - ty + 10.0f);

                    juce::Path rightShade;
                    rightShade.startNewSubPath(stickLeftX + stickW, ty);
                    rightShade.lineTo(stickLeftX + stickW + depthX + 6.0f, bty - 4.0f);
                    rightShade.lineTo(stickLeftX + stickW + depthX + 6.0f, by + 6.0f);
                    rightShade.lineTo(stickLeftX + stickW, by + 6.0f);
                    rightShade.closeSubPath();

                    juce::ColourGradient rightGrad(sideCol.brighter(0.04f).withAlpha(creaseFade), stickLeftX + stickW, ty,
                                                   sideCol.darker(0.14f).withAlpha(creaseFade), stickLeftX + stickW + depthX, by, false);
                    g.setGradientFill(rightGrad);
                    g.fillPath(rightShade);

                    juce::Path topShade;
                    topShade.startNewSubPath(stickLeftX - 4.0f, ty + crownSag * 0.35f);
                    topShade.lineTo(stickLeftX + depthX, bty - 4.0f);
                    topShade.lineTo(stickLeftX + stickW + depthX + 4.0f, bty - 4.0f);
                    topShade.lineTo(stickLeftX + stickW, ty + crownSag * 0.35f);
                    topShade.closeSubPath();

                    juce::ColourGradient topGrad(topCol.brighter(0.10f).withAlpha(creaseFade), stickLeftX, bty,
                                                 topCol.withAlpha(creaseFade), stickLeftX + stickW, ty, false);
                    g.setGradientFill(topGrad);
                    g.fillPath(topShade);

                    if (creaseFade > 0.35f)
                    {
                        g.setColour(sideCol.withAlpha(0.28f * creaseFade));
                        for (int tb = 1; tb < 8; ++tb)
                        {
                            const float notchX = stickLeftX + (static_cast<float>(tb) / 8.0f) * maxStickW;
                            if (notchX < stickLeftX + stickW - 5.0f)
                                g.drawLine(notchX, ty + 1.0f, notchX + depthX * 0.85f, bty + 2.0f, 1.0f);
                        }
                    }

                    g.setColour(juce::Colours::white.withAlpha(0.28f * creaseFade));
                    g.drawLine(stickLeftX + 2.0f, ty + crownSag * 0.35f + 0.8f,
                               stickLeftX + stickW - 2.0f, ty + crownSag * 0.35f + 0.8f, 1.4f);
                }

                if (meltSmooth > 0.05f)
                {
                    const float glossW = stickW * 0.62f;
                    const float glossH = juce::jmax(4.0f, stickH * 0.34f);
                    const float glossX = butterCenterX - glossW * 0.56f;
                    const float glossY = ty - depthY * 0.35f + crownSag * 0.65f + 2.0f;

                    juce::ColourGradient sheen(juce::Colours::white.withAlpha(0.42f * meltSmooth * solidAlpha),
                                               glossX + glossW * 0.5f, glossY,
                                               juce::Colours::white.withAlpha(0.0f),
                                               glossX + glossW * 0.5f, glossY + glossH, false);
                    g.setGradientFill(sheen);
                    g.fillEllipse(glossX, glossY, glossW, glossH);
                }
            }
        }

        // 7. Bright White Flaky Sea Salt Crystals (on solid stick OR shimmering in liquid butter)
        if (displayAmount > 0.008f && salted)
        {
            const int crystalCount = juce::jlimit(3, 14, static_cast<int>(std::ceil(displayAmount * 14.0f)));
            const float topY = bottomY - stickH;
            const float crownSag = meltSmooth * juce::jmin(6.5f * kVisScale, stickH * 0.28f);

            for (int c = 0; c < crystalCount; ++c)
            {
                const float fracX = 0.12f + 0.76f * std::fmod(static_cast<float>(c) * 0.37f + 0.11f, 1.0f);
                const float fracZ = 0.22f + 0.56f * std::fmod(static_cast<float>(c) * 0.61f + 0.23f, 1.0f);

                // Position blends smoothly from solid stick top down onto the liquid pool surface
                const float solidX = stickLeftX + fracX * stickW + fracZ * depthX;
                const float solidY = topY - fracZ * depthY + crownSag * 0.75f + 1.5f;

                const float ang = static_cast<float>(c) * 2.39996f;
                const float rad = 0.20f + 0.48f * std::fmod(static_cast<float>(c) * 0.43f, 1.0f);
                const float liqX = butterCenterX + std::cos(ang) * puddleRx * rad;
                const float liqY = puddleCy + std::sin(ang) * puddleRy * rad;

                const float sx = solidX * solidAlpha + liqX * (1.0f - solidAlpha);
                const float sy = solidY * solidAlpha + liqY * (1.0f - solidAlpha);
                const float a = 0.72f + 0.28f * solidAlpha;

                g.setColour(juce::Colours::white.withAlpha(a));
                g.fillRect(sx - 1.6f, sy - 1.6f, 3.2f, 3.2f);
                g.setColour(juce::Colour(0x55cfd4ea).withAlpha(a));
                g.drawRect(sx - 1.6f, sy - 1.6f, 3.2f, 3.2f, 0.6f);
            }
        }

        // 8. Rising Steam Wisps centered over the butter / liquid pool
        if (displayAmount > 0.008f && displayHeat > 0.48f)
        {
            const float steamStrength = juce::jlimit(0.0f, 1.0f, (displayHeat - 0.48f) / 0.52f) * (0.35f + 0.65f * displayAmount);
            const int wispCount = juce::jlimit(1, 5, static_cast<int>(std::ceil(displayAmount * 5.0f)));
            const float spanW = juce::jmax(baseStickW, puddleRx * 1.25f);
            const float startX = butterCenterX - spanW * 0.42f;
            const float steamY0 = (bottomY - stickH * solidAlpha) - 6.0f;

            for (int i = 0; i < wispCount; ++i)
            {
                const float frac = (wispCount == 1) ? 0.5f : (static_cast<float>(i) / static_cast<float>(wispCount - 1));
                const float phase = std::fmod(animPhase * 0.44f + static_cast<float>(i) * 0.23f, 1.0f);
                const float baseX = startX + frac * (spanW * 0.84f);
                const float baseY = steamY0 - phase * (68.0f * kVisScale);
                const float alpha = std::sin(phase * juce::MathConstants<float>::pi) * 0.30f * steamStrength;

                juce::Path wisp;
                wisp.startNewSubPath(baseX, baseY + 20.0f);
                wisp.cubicTo(baseX - 8.0f * std::sin(animPhase + static_cast<float>(i)), baseY + 10.0f,
                             baseX + 8.0f * std::cos(animPhase + static_cast<float>(i)), baseY + 2.0f,
                             baseX, baseY - 10.0f);

                g.setColour(juce::Colour(0xfffff8e6).withAlpha(alpha));
                g.strokePath(wisp, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
            }
        }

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
    float targetHeat = 0.28f;
    float targetRms = 0.0f;
    float targetGrDb = 0.0f;

    float displayAmount = 0.5f;
    float displayHeat = 0.28f;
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

        // 2. Chilled Interior Cavity
        const auto interior = getInteriorRect();
        juce::ColourGradient coldLight(juce::Colour(0xff2c3f4d), interior.getCentreX(), interior.getY(),
                                       juce::Colour(0xff141c22), interior.getCentreX(), interior.getBottom(), false);
        g.setGradientFill(coldLight);
        g.fillRoundedRectangle(interior, 8.0f);

        juce::ColourGradient ledGlow(juce::Colour(0x66bfeaff), interior.getCentreX(), interior.getY() + 2.0f,
                                     juce::Colour(0x00bfeaff), interior.getCentreX(), interior.getY() + 36.0f, false);
        g.setGradientFill(ledGlow);
        g.fillRoundedRectangle(interior.withHeight(38.0f), 8.0f);

        g.setColour(juce::Colour(0xffcdeeff));
        g.fillRoundedRectangle(interior.getCentreX() - 28.0f, interior.getY() + 3.0f, 56.0f, 3.0f, 1.5f);

        g.setColour(juce::Colour(0xff495560));
        g.drawRoundedRectangle(interior, 8.0f, 1.3f);

        // 3. Three Glass Shelves with Clickable Butter Blocks
        struct FridgeItem
        {
            const char *name;
            juce::Colour blockCol;
            juce::Colour foilCol;
            juce::Colour accentCol;
        };

        const std::array<FridgeItem, 3> items{{{"MARGARINE", juce::Colour(0xfff6f2de), juce::Colour(0xff74b574), juce::Colour(0xff89c789)},
                                               {"STANDARD", juce::Colour(0xfffce68b), juce::Colour(0xff4d88c4), juce::Colour(0xfff2c94c)},
                                               {"GRASS FED", juce::Colour(0xffffcb3c), juce::Colour(0xffc98916), juce::Colour(0xfff6b91a)}}};

        for (int i = 0; i < 3; ++i)
        {
            const auto shelfRect = getShelfRect(i);
            const bool isSelected = (selectedType == i);
            const bool isHovered = (hoveredType == i);
            const auto &item = items[static_cast<size_t>(i)];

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

            // Glass shelf ledge
            const float ledgeY = shelfRect.getBottom() - 6.0f;
            g.setColour(juce::Colour(0x55a8d6eb));
            g.fillRoundedRectangle(shelfRect.getX() + 4.0f, ledgeY, shelfRect.getWidth() - 8.0f, 3.2f, 1.5f);
            g.setColour(juce::Colour(0x88e6f7ff));
            g.drawHorizontalLine(static_cast<int>(ledgeY), shelfRect.getX() + 5.0f, shelfRect.getRight() - 5.0f);

            // Mini 3D Butter Block
            const float liftY = isSelected ? -2.5f : (isHovered ? -1.0f : 0.0f);
            const float blockW = shelfRect.getWidth() * 0.62f;
            const float blockH = 24.0f;
            const float blockX = shelfRect.getCentreX() - blockW * 0.5f - 3.0f;
            const float blockY = ledgeY - blockH - 18.0f + liftY;
            const float dx = 7.0f;
            const float dy = 6.0f;

            g.setColour(juce::Colour(0x55000000));
            g.fillEllipse(blockX + 4.0f, ledgeY - 21.0f, blockW + 2.0f, 5.0f);

            juce::Path topP;
            topP.startNewSubPath(blockX, blockY);
            topP.lineTo(blockX + dx, blockY - dy);
            topP.lineTo(blockX + blockW + dx, blockY - dy);
            topP.lineTo(blockX + blockW, blockY);
            topP.closeSubPath();
            g.setColour(item.blockCol.brighter(0.10f));
            g.fillPath(topP);

            juce::Path sideP;
            sideP.startNewSubPath(blockX + blockW, blockY);
            sideP.lineTo(blockX + blockW + dx, blockY - dy);
            sideP.lineTo(blockX + blockW + dx, blockY + blockH - dy);
            sideP.lineTo(blockX + blockW, blockY + blockH);
            sideP.closeSubPath();
            g.setColour(item.blockCol.darker(0.20f));
            g.fillPath(sideP);

            g.setColour(item.blockCol);
            g.fillRoundedRectangle(blockX, blockY, blockW, blockH, 2.5f);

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

            g.setColour(juce::Colour(0xddffffff));
            g.fillRect(bandX + 5.0f, blockY + blockH * 0.5f - 1.2f, bandW - 10.0f, 2.4f);

            g.setColour(isSelected ? item.accentCol : juce::Colour(0xffdde6ee));
            g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
            g.drawText(item.name,
                       static_cast<int>(shelfRect.getX()) + 4,
                       static_cast<int>(ledgeY - 19.0f),
                       static_cast<int>(shelfRect.getWidth()) - 8,
                       15,
                       juce::Justification::centred);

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
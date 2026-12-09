#include "LavaLamp.h"
#include "../dsp/DspUtils.h"

using namespace juce;
using magma::smoothstep;

namespace
{
constexpr float kGlassAspect = 0.50f / 0.30f; // glass height / glass bottom width

float levelToAmount (float rms) noexcept
{
    const float db = 20.0f * std::log10 (rms + 1.0e-6f);
    return jlimit (0.0f, 1.0f, (db + 48.0f) / 40.0f); // -48 dBFS -> 0, -8 dBFS -> 1
}

float follow (float current, float target, float dt, float attack, float release) noexcept
{
    const float tau = target > current ? attack : release;
    return current + (target - current) * (1.0f - std::exp (-dt / tau));
}

void fillMetal (Graphics& g, const Path& p, Rectangle<float> b, Colour glow, float glowAmount, bool glowFromTop)
{
    ColourGradient metal (Colour (0xff2a2733), b.getX(), 0.0f, Colour (0xff1c1a24), b.getRight(), 0.0f, false);
    metal.addColour (0.18, Colour (0xff8d8a9c));
    metal.addColour (0.34, Colour (0xffd9d6e6));
    metal.addColour (0.50, Colour (0xff9c98ad));
    metal.addColour (0.78, Colour (0xff5b5769));
    g.setGradientFill (metal);
    g.fillPath (p);

    // UV poster reflected on the left, lava light on the right / near the glass
    ColourGradient uv (Colour (0x55a14bff), b.getX(), b.getCentreY(), Colour (0x00a14bff), b.getCentreX(), b.getCentreY(), false);
    g.setGradientFill (uv);
    g.fillPath (p);
    const float y0 = glowFromTop ? b.getY() : b.getBottom();
    const float y1 = glowFromTop ? b.getY() + b.getHeight() * 0.7f : b.getY();
    ColourGradient warm (glow.withAlpha (0.65f * glowAmount), b.getCentreX(), y0, glow.withAlpha (0.0f), b.getCentreX(), y1, false);
    g.setGradientFill (warm);
    g.fillPath (p);

    g.setColour (Colours::black.withAlpha (0.55f));
    g.strokePath (p, PathStrokeType (1.0f));
}
} // namespace

LavaLamp::LavaLamp (MagmaMeters& m) : meters (m)
{
    setOpaque (false);
    setInterceptsMouseClicks (false, false);

    for (int i = 0; i < 6; ++i)
    {
        Blob b;
        b.x = 0.5f + (rng.nextFloat() - 0.5f) * 0.25f;
        b.y = 0.2f + rng.nextFloat() * 0.75f;
        b.vx = b.vy = 0.0f;
        b.r = 0.095f + rng.nextFloat() * 0.075f;
        b.temp = rng.nextFloat();
        b.phase = rng.nextFloat() * MathConstants<float>::twoPi;
        blobs.push_back (b);
    }
    bubbles.reserve (64);
    field = Image (Image::ARGB, gridW, gridH, true);
    lastTick = Time::getMillisecondCounterHiRes();
    startTimerHz (30);
}

LavaLamp::~LavaLamp() { stopTimer(); }

void LavaLamp::resized() { buildGeometry(); }

void LavaLamp::buildGeometry()
{
    const auto b = getLocalBounds().toFloat();
    unit = jmin (b.getHeight() * 0.94f, b.getWidth() / 0.42f);
    const float u = unit;
    const float cx = b.getCentreX();
    const float y0 = b.getCentreY() - u * 0.5f;

    auto trapezoid = [cx] (float yTop, float yBot, float hwTop, float hwBot)
    {
        Path p;
        p.startNewSubPath (cx - hwTop, yTop);
        p.lineTo (cx + hwTop, yTop);
        p.lineTo (cx + hwBot, yBot);
        p.lineTo (cx - hwBot, yBot);
        p.closeSubPath();
        return p;
    };

    // proportions follow a classic 1970s lamp: cone cap, tapered glass, hourglass base
    cap = trapezoid (y0, y0 + 0.12f * u, 0.042f * u, 0.077f * u);
    cap = cap.createPathWithRoundedCorners (0.01f * u);
    glass = trapezoid (y0 + 0.118f * u, y0 + 0.625f * u, 0.075f * u, 0.15f * u);
    glass = glass.createPathWithRoundedCorners (0.02f * u);
    baseUpper = trapezoid (y0 + 0.615f * u, y0 + 0.805f * u, 0.158f * u, 0.085f * u);
    baseLower = trapezoid (y0 + 0.80f * u, y0 + 1.0f * u, 0.085f * u, 0.152f * u);
    baseLower = baseLower.createPathWithRoundedCorners (0.008f * u);
    glassBox = { cx - 0.15f * u, y0 + 0.12f * u, 0.30f * u, 0.50f * u };
}

float LavaLamp::halfWidthAt (float y) const noexcept
{
    return 0.25f + 0.25f * jlimit (0.0f, 1.0f, y);
}

Colour LavaLamp::waxColour (float temp) const
{
    const Colour cold = Colour (200, 40, 205).interpolatedWith (Colour (255, 38, 70), heat);
    const Colour hotBase = Colour (255, 95, 175).interpolatedWith (Colour (255, 135, 28), heat);
    const Colour hot = hotBase.interpolatedWith (Colour (255, 232, 95), wet);
    return cold.interpolatedWith (hot, jlimit (0.0f, 1.0f, temp));
}

void LavaLamp::spawnBubbles (int count)
{
    for (int i = 0; i < count && bubbles.size() < 60; ++i)
    {
        Bubble b;
        b.y = 0.97f;
        b.x = 0.5f + (rng.nextFloat() * 2.0f - 1.0f) * halfWidthAt (b.y) * 0.75f;
        b.vy = -(0.18f + rng.nextFloat() * 0.25f) * (1.0f + heat);
        b.r = 0.010f + rng.nextFloat() * 0.022f;
        b.wobble = rng.nextFloat() * MathConstants<float>::twoPi;
        b.life = 1.0f;
        bubbles.push_back (b);
    }
}

void LavaLamp::step (float dt, float inRms, float wetRms, float peak)
{
    clock += dt;
    heat = follow (heat, levelToAmount (inRms), dt, 0.12f, 0.9f);
    wet = follow (wet, levelToAmount (wetRms), dt, 0.10f, 1.2f);

    // bubbles on input transients, plus a gentle simmer while audio is flowing
    cooldown -= dt;
    if (peak > slowPeak * 1.7f && peak > 0.04f && cooldown <= 0.0f)
    {
        spawnBubbles (2 + (int) (peak * 8.0f));
        cooldown = 0.07f;
    }
    slowPeak += (peak - slowPeak) * (peak > slowPeak ? 0.25f : 0.06f);
    if (rng.nextFloat() < heat * dt * 5.0f)
        spawnBubbles (1);

    const float speed = 1.0f + 2.2f * heat;
    const float heatRate = 0.10f + 0.9f * heat;

    for (auto& b : blobs)
    {
        b.temp += dt * speed * (heatRate * smoothstep (0.72f, 1.0f, b.y)
                                - 0.16f * smoothstep (0.5f, 0.05f, b.y)
                                - 0.015f * (b.temp - 0.45f));
        b.temp = jlimit (0.0f, 1.0f, b.temp);

        b.vy += -(b.temp - 0.5f) * 0.35f * speed * dt;
        b.vy *= std::exp (-1.2f * dt);
        b.vy = jlimit (-0.18f * speed, 0.18f * speed, b.vy);
        b.vx += ((rng.nextFloat() - 0.5f) * 0.06f + 0.02f * std::sin (clock * 0.3f + b.phase)) * dt * speed;
        b.vx *= std::exp (-2.0f * dt);
        b.x += b.vx * dt;
        b.y += b.vy * dt;

        const float yMin = b.r / kGlassAspect * 0.6f;
        const float yMax = 1.0f - b.r / kGlassAspect * 0.3f;
        if (b.y < yMin) { b.y = yMin; b.vy = std::abs (b.vy) * 0.2f; }
        if (b.y > yMax) { b.y = yMax; b.vy = -std::abs (b.vy) * 0.2f; }

        const float maxOff = jmax (0.0f, halfWidthAt (b.y) - b.r * 0.7f);
        if (std::abs (b.x - 0.5f) > maxOff)
        {
            b.x = 0.5f + (b.x > 0.5f ? maxOff : -maxOff);
            b.vx *= -0.3f;
        }
    }

    for (auto& bb : bubbles)
    {
        bb.y += bb.vy * dt;
        bb.x += std::sin (clock * 3.0f + bb.wobble) * 0.03f * dt;
        if (bb.y < 0.12f) bb.life -= dt * 3.0f;
    }
    bubbles.erase (std::remove_if (bubbles.begin(), bubbles.end(), [] (const Bubble& b) { return b.life <= 0.0f || b.y < 0.0f; }),
                   bubbles.end());
}

void LavaLamp::renderField()
{
    struct Src { float x, y, r2, cr, cg, cb; };
    Src src[16];
    int n = 0;
    for (auto& b : blobs)
    {
        const float r = b.r * (1.0f + 0.30f * wet + 0.06f * std::sin (clock * 0.8f + b.phase));
        const auto c = waxColour (b.temp);
        src[n++] = { b.x, b.y * kGlassAspect, r * r, c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() };
    }
    {
        const auto hot = waxColour (0.85f);
        const float rb = 0.36f * (1.0f + 0.12f * wet);
        src[n++] = { 0.5f, 1.06f * kGlassAspect, rb * rb, hot.getFloatRed(), hot.getFloatGreen(), hot.getFloatBlue() };
        const auto cold = waxColour (0.1f);
        src[n++] = { 0.5f, -0.035f * kGlassAspect, 0.13f * 0.13f, cold.getFloatRed(), cold.getFloatGreen(), cold.getFloatBlue() };
    }

    Image::BitmapData data (field, Image::BitmapData::writeOnly);
    const float invW = 1.0f / (float) gridW;
    for (int j = 0; j < gridH; ++j)
    {
        const float py = ((float) j + 0.5f) * invW;           // glass-width units
        const float yn = py / kGlassAspect;                    // 0..1 height
        const float light = 0.72f + 0.38f * yn;               // bulb at the bottom
        for (int i = 0; i < gridW; ++i)
        {
            const float px = ((float) i + 0.5f) * invW;
            float sum = 0.0f, r = 0.0f, g = 0.0f, bl = 0.0f;
            for (int k = 0; k < n; ++k)
            {
                const float dx = px - src[k].x;
                const float dy = py - src[k].y;
                const float f = src[k].r2 / (dx * dx + dy * dy + 1.0e-5f);
                sum += f; r += f * src[k].cr; g += f * src[k].cg; bl += f * src[k].cb;
            }
            const float alpha = smoothstep (0.94f, 1.06f, sum);
            if (alpha <= 0.0f)
            {
                data.setPixelColour (i, j, Colours::transparentBlack);
                continue;
            }
            const float inv = 1.0f / sum;
            // waxy shading: darker rim, glowing core
            const float core = jlimit (0.0f, 1.0f, (sum - 1.0f) / 2.5f);
            const float shade = light * (0.62f + 0.6f * std::sqrt (core));
            data.setPixelColour (i, j, Colour::fromFloatRGBA (jmin (1.0f, r * inv * shade + core * 0.12f),
                                                              jmin (1.0f, g * inv * shade + core * 0.10f),
                                                              jmin (1.0f, bl * inv * shade),
                                                              alpha));
        }
    }
}

void LavaLamp::simulate (float seconds, float inputLevel, float wetLevel, bool transients)
{
    const float dt = 1.0f / 30.0f;
    for (float t = 0.0f; t < seconds; t += dt)
    {
        const float peak = transients && std::fmod (t, 0.5f) < dt ? inputLevel * 3.0f : inputLevel * 1.2f;
        step (dt, inputLevel, wetLevel, peak);
    }
    renderField();
    repaint();
}

void LavaLamp::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    const float dt = jlimit (0.0f, 0.1f, (float) ((now - lastTick) * 0.001));
    lastTick = now;
    if (! isShowing())
        return;

    step (dt, meters.inputRms.load(), meters.wetRms.load(), meters.inputPeak.exchange (0.0f));
    renderField();
    repaint();
}

void LavaLamp::paint (Graphics& g)
{
    if (glassBox.isEmpty())
        return;

    const auto glow = waxColour (0.65f);
    const auto gc = glassBox.getCentre();
    const float u = unit;

    // halo on the poster behind the lamp
    {
        const float a = jlimit (0.0f, 1.0f, 0.20f + 0.45f * wet + 0.15f * heat);
        ColourGradient halo (glow.withAlpha (a), gc.x, gc.y + 0.05f * u, glow.withAlpha (0.0f), gc.x + 0.55f * u, gc.y + 0.05f * u, true);
        halo.addColour (0.35, glow.withAlpha (a * 0.45f));
        g.setGradientFill (halo);
        g.fillEllipse (Rectangle<float> (1.1f * u, 1.2f * u).withCentre (gc.translated (0.0f, 0.05f * u)));
    }

    // base
    fillMetal (g, baseLower, baseLower.getBounds(), glow, 0.35f + 0.3f * wet, false);
    fillMetal (g, baseUpper, baseUpper.getBounds(), glow, 0.7f + 0.3f * wet, true);

    // glass contents
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (glass);

        const Colour liquidTop = Colour (38, 6, 64).interpolatedWith (Colour (84, 6, 40), heat);
        const Colour liquidBottom = Colour (140, 22, 150).interpolatedWith (Colour (228, 42, 62), heat).brighter (0.35f * wet);
        g.setGradientFill (ColourGradient (liquidTop, gc.x, glassBox.getY(), liquidBottom, gc.x, glassBox.getBottom(), false));
        g.fillRect (glassBox);

        ColourGradient bulb (glow.brighter (0.3f).withAlpha (0.75f), gc.x, glassBox.getBottom(),
                             glow.withAlpha (0.0f), gc.x, glassBox.getBottom() - 0.28f * u, true);
        g.setGradientFill (bulb);
        g.fillRect (glassBox);

        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (field, glassBox, RectanglePlacement::stretchToFit);

        for (auto& b : bubbles)
        {
            const float bx = glassBox.getX() + b.x * glassBox.getWidth();
            const float by = glassBox.getY() + b.y * glassBox.getHeight();
            const float br = b.r * glassBox.getWidth();
            const auto col = waxColour (0.9f).brighter (0.2f);
            g.setColour (col.withAlpha (0.55f * b.life));
            g.fillEllipse (bx - br, by - br, br * 2.0f, br * 2.0f);
            g.setColour (Colours::white.withAlpha (0.65f * b.life));
            g.fillEllipse (bx - br * 0.45f, by - br * 0.55f, br * 0.5f, br * 0.5f);
        }

        // glass reflections
        ColourGradient sheen (Colours::white.withAlpha (0.0f), glassBox.getX(), 0.0f, Colours::white.withAlpha (0.0f), glassBox.getRight(), 0.0f, false);
        sheen.addColour (0.16, Colours::white.withAlpha (0.20f));
        sheen.addColour (0.24, Colours::white.withAlpha (0.03f));
        sheen.addColour (0.84, Colours::white.withAlpha (0.0f));
        sheen.addColour (0.88, Colours::white.withAlpha (0.10f));
        g.setGradientFill (sheen);
        g.fillRect (glassBox);
    }
    g.setColour (Colours::white.withAlpha (0.22f));
    g.strokePath (glass, PathStrokeType (1.2f));

    // cap, lit from below by the lava
    fillMetal (g, cap, cap.getBounds(), glow, 0.45f + 0.35f * wet, false);
}

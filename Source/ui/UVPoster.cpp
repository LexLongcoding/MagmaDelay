#include "UVPoster.h"

using namespace juce;

namespace
{
const Colour kPink   { 0xffff2bd6 };
const Colour kOrange { 0xffff7a1a };
const Colour kYellow { 0xffffe81a };
const Colour kAcid   { 0xffc6ff1a };
const Colour kCyan   { 0xff19f0ff };
const Colour kViolet { 0xffa14bff };
const Colour kBlue   { 0xff5a6bff };

struct Ctx
{
    Graphics& g;
    Random& rng;
    float w, h, sc; // sc = size scale (1.0 at 600 px short side)

    Point<float> at (float nx, float ny) const { return { nx * w, ny * h }; }
    float rf (float lo, float hi) { return lo + rng.nextFloat() * (hi - lo); }
};

void glowStroke (Graphics& g, const Path& p, Colour c, float width, float glow = 1.0f)
{
    const PathStrokeType::JointStyle j = PathStrokeType::curved;
    const PathStrokeType::EndCapStyle e = PathStrokeType::rounded;
    g.setColour (c.withMultipliedAlpha (0.05f * glow)); g.strokePath (p, PathStrokeType (width * 7.0f, j, e));
    g.setColour (c.withMultipliedAlpha (0.10f * glow)); g.strokePath (p, PathStrokeType (width * 3.8f, j, e));
    g.setColour (c.withMultipliedAlpha (0.22f * glow)); g.strokePath (p, PathStrokeType (width * 2.0f, j, e));
    g.setColour (c);                                    g.strokePath (p, PathStrokeType (width, j, e));
}

// A tapered, curved grass blade
Path blade (Point<float> base, Point<float> ctrl, Point<float> tip, float width)
{
    Array<Point<float>> left, right;
    const int steps = 18;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        const float u = 1.0f - t;
        const Point<float> pt = base * (u * u) + ctrl * (2.0f * u * t) + tip * (t * t);
        const Point<float> d = (ctrl - base) * (2.0f * u) + (tip - ctrl) * (2.0f * t);
        const float len = jmax (0.001f, d.getDistanceFromOrigin());
        const Point<float> n (-d.y / len, d.x / len);
        const float hw = 0.5f * width * std::pow (u, 0.85f) + 0.3f;
        left.add (pt + n * hw);
        right.add (pt - n * hw);
    }
    Path p;
    p.startNewSubPath (left[0]);
    for (int i = 1; i < left.size(); ++i) p.lineTo (left[i]);
    for (int i = right.size(); --i >= 0;) p.lineTo (right[i]);
    p.closeSubPath();
    return p;
}

void drawBlades (Ctx& c, int count, float alpha, bool foreground)
{
    for (int i = 0; i < count; ++i)
    {
        const float bx = c.rf (-0.1f, 1.1f) * c.w;
        const float lean = c.rf (-0.55f, 0.55f) * c.w;
        const float height = c.rf (0.45f, 1.05f) * c.h;
        const Point<float> base (bx, c.h + 20.0f);
        const Point<float> tip (bx + lean, c.h - height);
        const Point<float> ctrl (bx + lean * c.rf (-0.2f, 0.4f), c.h - height * c.rf (0.4f, 0.7f));
        const float width = c.rf (5.0f, foreground ? 22.0f : 14.0f) * c.sc;
        const Path p = blade (base, ctrl, tip, width);

        const Colour body = (foreground ? kViolet : kBlue).withMultipliedBrightness (foreground ? 0.75f : 0.45f);
        const Colour edge = c.rng.nextBool() ? kCyan : kViolet.brighter (0.4f);
        ColourGradient grad (body.withAlpha (alpha * 0.2f), base.x, base.y,
                             body.interpolatedWith (edge, 0.5f).withAlpha (alpha), tip.x, tip.y, false);
        c.g.setGradientFill (grad);
        c.g.fillPath (p);
        glowStroke (c.g, p, edge.withAlpha (alpha * (foreground ? 0.55f : 0.25f)), 0.8f * c.sc, foreground ? 0.8f : 0.4f);
    }
}

// Feathery, carrot-leaf style frond: a curved stem with alternating side branches,
// recursing a couple of levels and ending in little lobed leaflets.
void buildFrond (Ctx& c, Path* stems, Path& leaves, Point<float> start, float angle, float length, int depth)
{
    const int steps = 10;
    const float curl = c.rf (-0.035f, 0.035f);
    Point<float> p = start;
    float a = angle;
    const float stepLen = length / (float) steps;
    stems[depth].startNewSubPath (p);

    for (int i = 1; i <= steps; ++i)
    {
        a += curl;
        p += Point<float> (std::sin (a), -std::cos (a)) * stepLen;
        stems[depth].lineTo (p);

        const float t = (float) i / (float) steps;
        if (i >= 2 && i < steps && (i % 2 == 0 || depth == 0))
        {
            const float side = (i / 2) % 2 == 0 ? 1.0f : -1.0f;
            for (float s : { side, -side })
            {
                const float branchAngle = a + s * c.rf (0.75f, 1.05f);
                const float branchLen = length * 0.42f * (1.0f - t * 0.55f);
                if (depth > 0)
                    buildFrond (c, stems, leaves, p, branchAngle, branchLen, depth - 1);
                else
                {
                    // leaflet: three lobes
                    Path leaf;
                    const float L = jmax (2.0f, branchLen * 0.9f);
                    const float W = L * 0.32f;
                    leaf.addEllipse (-W * 0.5f, -L, W, L);
                    leaf.addEllipse (-W * 0.5f, -L * 0.75f, W * 0.8f, L * 0.55f);
                    leaf.applyTransform (AffineTransform::rotation (0.45f).translated (-W * 0.15f, 0.0f));
                    Path lobe2;
                    lobe2.addEllipse (-W * 0.4f, -L * 0.75f, W * 0.8f, L * 0.55f);
                    lobe2.applyTransform (AffineTransform::rotation (-0.45f));
                    leaf.addPath (lobe2);
                    leaf.applyTransform (AffineTransform::rotation (branchAngle).translated (p));
                    leaves.addPath (leaf);
                }
            }
        }
    }

    if (depth == 0)
    {
        Path tipLeaf;
        const float L = stepLen * 2.2f;
        tipLeaf.addEllipse (-L * 0.16f, -L, L * 0.32f, L);
        tipLeaf.applyTransform (AffineTransform::rotation (a).translated (p));
        leaves.addPath (tipLeaf);
    }
}

void drawFrond (Ctx& c, Point<float> start, float angle, float length, Colour colour, int depth)
{
    Path stems[3];
    Path leaves;
    buildFrond (c, stems, leaves, start, angle, length, depth);
    const float widths[3] = { 0.9f, 1.4f, 2.2f };
    for (int d = 0; d <= depth; ++d)
        glowStroke (c.g, stems[d], colour.withAlpha (0.85f), widths[d] * c.sc, 0.9f);

    c.g.setColour (colour.withAlpha (0.06f));
    c.g.strokePath (leaves, PathStrokeType (6.0f * c.sc));
    c.g.setColour (colour.withAlpha (0.16f));
    c.g.strokePath (leaves, PathStrokeType (2.5f * c.sc));
    ColourGradient grad (colour.brighter (0.5f).withAlpha (0.95f), start.x, start.y,
                         colour.withRotatedHue (0.08f).withAlpha (0.85f),
                         start.x + std::sin (angle) * length, start.y - std::cos (angle) * length, false);
    c.g.setGradientFill (grad);
    c.g.fillPath (leaves);
}

void drawFlower (Ctx& c, Point<float> centre, float radius, int petals, bool broad, Colour inner, Colour outer)
{
    // halo
    ColourGradient halo (outer.withAlpha (0.28f), centre.x, centre.y,
                         outer.withAlpha (0.0f), centre.x + radius * 1.9f, centre.y, true);
    c.g.setGradientFill (halo);
    c.g.fillEllipse (Rectangle<float> (radius * 3.8f, radius * 3.8f).withCentre (centre));

    const float rot = c.rf (0.0f, MathConstants<float>::twoPi);
    for (int layer = 0; layer < (broad ? 1 : 2); ++layer)
    {
        Path all;
        const float lr = radius * (layer == 0 ? 1.0f : 0.72f);
        for (int k = 0; k < petals; ++k)
        {
            const float a = rot + (float) k * MathConstants<float>::twoPi / (float) petals
                            + (layer == 1 ? MathConstants<float>::pi / (float) petals : 0.0f);
            const float len = lr * c.rf (0.88f, 1.05f);
            const float wid = broad ? len * 0.78f : len * 0.24f;
            Path petal;
            petal.startNewSubPath (0.0f, 0.0f);
            petal.cubicTo (-wid * 0.7f, -len * 0.25f, -wid * 0.55f, -len * 0.95f, 0.0f, -len);
            petal.cubicTo (wid * 0.55f, -len * 0.95f, wid * 0.7f, -len * 0.25f, 0.0f, 0.0f);
            petal.closeSubPath();
            petal.applyTransform (AffineTransform::rotation (a).translated (centre));
            all.addPath (petal);
        }
        const Colour li = layer == 0 ? inner : inner.brighter (0.3f);
        const Colour lo = layer == 0 ? outer : outer.withRotatedHue (0.06f);
        ColourGradient grad (li, centre.x, centre.y, lo, centre.x + lr, centre.y, true);
        grad.addColour (0.55, li.interpolatedWith (lo, 0.6f));
        glowStroke (c.g, all, lo.brighter (0.4f).withAlpha (0.6f), 1.0f * c.sc, 0.8f);
        c.g.setGradientFill (grad);
        c.g.fillPath (all);
        c.g.setColour (Colours::white.withAlpha (0.35f));
        c.g.strokePath (all, PathStrokeType (0.7f * c.sc));
    }

    // centre disc with pollen dots
    const float cr = radius * (broad ? 0.26f : 0.2f);
    ColourGradient disc (kYellow, centre.x - cr * 0.3f, centre.y - cr * 0.3f, kOrange.darker (0.4f), centre.x + cr, centre.y + cr, true);
    c.g.setGradientFill (disc);
    c.g.fillEllipse (Rectangle<float> (cr * 2.0f, cr * 2.0f).withCentre (centre));
    for (int i = 0; i < 22; ++i)
    {
        const float a = (float) i * 2.39996f;
        const float rr = cr * std::sqrt ((float) i / 22.0f) * 0.9f;
        const auto d = centre.getPointOnCircumference (rr, a);
        c.g.setColour (kAcid.withAlpha (0.9f));
        c.g.fillEllipse (Rectangle<float> (1.6f * c.sc, 1.6f * c.sc).withCentre (d));
    }
}

void drawSparkles (Ctx& c, int count)
{
    const Colour cols[] = { kCyan, kPink, kAcid, kYellow, kViolet };
    for (int i = 0; i < count; ++i)
    {
        const auto p = c.at (c.rng.nextFloat(), c.rng.nextFloat());
        const float r = c.rf (0.6f, 2.2f) * c.sc;
        const Colour col = cols[c.rng.nextInt (5)];
        c.g.setColour (col.withAlpha (0.12f));
        c.g.fillEllipse (Rectangle<float> (r * 6.0f, r * 6.0f).withCentre (p));
        c.g.setColour (col.withAlpha (0.9f));
        c.g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (p));
    }
}
} // namespace

Image UVPoster::render (int width, int height, uint32 seed)
{
    width = jmax (16, width);
    height = jmax (16, height);
    Image img (Image::ARGB, width, height, true);
    Graphics g (img);
    Random rng ((int64) seed);
    Ctx c { g, rng, (float) width, (float) height, (float) jmin (width, height) / 600.0f };

    // deep black-light background with a violet bloom
    g.fillAll (Colour (0xff07020f));
    {
        ColourGradient bloom (Colour (0xff2a0b4a), c.w * 0.5f, c.h * 0.55f, Colour (0x0007020f), c.w * 0.5f + c.w * 0.65f, c.h * 0.55f, true);
        g.setGradientFill (bloom);
        g.fillAll();
        ColourGradient bloom2 (Colour (0x55ff2bd6), c.w * 0.15f, c.h * 0.9f, Colour (0x00ff2bd6), c.w * 0.15f + c.w * 0.4f, c.h * 0.9f, true);
        g.setGradientFill (bloom2);
        g.fillAll();
        ColourGradient bloom3 (Colour (0x4419f0ff), c.w * 0.9f, c.h * 0.1f, Colour (0x0019f0ff), c.w * 0.9f + c.w * 0.35f, c.h * 0.1f, true);
        g.setGradientFill (bloom3);
        g.fillAll();
    }

    // back layer: dim grass and fronds
    drawBlades (c, 34, 0.55f, false);
    const Colour frondCols[] = { kCyan, kViolet.brighter (0.3f), kPink, kAcid, kBlue.brighter (0.4f) };
    for (int i = 0; i < 7; ++i)
    {
        const auto start = c.at (c.rf (-0.05f, 1.05f), c.rf (0.85f, 1.1f));
        drawFrond (c, start, c.rf (-0.7f, 0.7f), c.rf (0.35f, 0.6f) * c.h, frondCols[i % 5].withMultipliedBrightness (0.6f), 2);
    }

    // flowers
    struct F { float x, y, r; int petals; bool broad; Colour in, out; };
    const F flowers[] = {
        { 0.10f, 0.22f, 0.16f, 16, false, kYellow, kPink },
        { 0.88f, 0.18f, 0.13f,  6, true,  kPink,   kViolet },
        { 0.06f, 0.80f, 0.18f,  7, true,  kYellow, kOrange },
        { 0.93f, 0.76f, 0.19f, 20, false, kAcid,   kCyan },
        { 0.33f, 0.93f, 0.10f,  5, true,  kCyan,   kBlue },
        { 0.71f, 0.14f, 0.09f, 14, false, kYellow, kOrange },
        { 0.60f, 0.97f, 0.08f,  6, true,  kYellow, kPink },
        { 0.27f, 0.47f, 0.07f, 12, false, kPink,   kViolet },
        { 0.76f, 0.47f, 0.08f,  5, true,  kAcid,   kPink },
        { 0.44f, 0.12f, 0.06f, 10, false, kCyan,   kViolet },
    };
    const float minSide = jmin (c.w, c.h);
    for (auto& f : flowers)
        drawFlower (c, c.at (f.x, f.y), f.r * minSide, f.petals, f.broad, f.in, f.out);

    // front layer: brighter fronds and blades crossing the frame
    for (int i = 0; i < 6; ++i)
    {
        const bool fromLeft = i % 2 == 0;
        const auto start = c.at (fromLeft ? c.rf (-0.05f, 0.25f) : c.rf (0.75f, 1.05f), c.rf (0.9f, 1.08f));
        drawFrond (c, start, (fromLeft ? 1.0f : -1.0f) * c.rf (0.1f, 0.6f), c.rf (0.4f, 0.75f) * c.h, frondCols[(i + 2) % 5], 2);
    }
    drawBlades (c, 12, 0.9f, true);
    drawSparkles (c, 150);

    // print grain + vignette
    for (int i = 0; i < width * height / 90; ++i)
    {
        g.setColour (rng.nextBool() ? Colours::white.withAlpha (0.035f) : Colours::black.withAlpha (0.08f));
        g.fillRect ((float) rng.nextInt (width), (float) rng.nextInt (height), 1.0f, 1.0f);
    }
    ColourGradient vignette (Colours::transparentBlack, c.w * 0.5f, c.h * 0.5f, Colours::black.withAlpha (0.65f),
                             c.w * 0.5f + jmax (c.w, c.h) * 0.72f, c.h * 0.5f, true);
    g.setGradientFill (vignette);
    g.fillAll();
    return img;
}

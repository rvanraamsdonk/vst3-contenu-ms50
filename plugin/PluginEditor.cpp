#include "PluginEditor.h"
#include "contenu/ui/Theme.h"
#include "FontData.h"
#include "ManualData.h"

namespace
{
using layout::toPanel;
constexpr float kPi = juce::MathConstants<float>::pi;

// Panel colours, sampled from the front photo of a unit (a third-party picture, not in the repository).
const juce::Colour panelFace (0xff32363a), legend (0xffe6e9ea), stripTop (0xff3d4145), stripBottom (0xff2a2d30);
const juce::Colour meterTop (0xfffee58a), meterBottom (0xfff4d367), buttonIvory (0xfff1e3a4), lampRed (0xffff3b2f);
const juce::Colour cableColours[5] = { juce::Colour (0xffd43a2f), juce::Colour (0xffe8b820), juce::Colour (0xff1f9a6a),
                                       juce::Colour (0xffe8742a), juce::Colour (0xff3a3b3e) };

namespace cn   // Contenu tokens, dark theme: the bar, the keys, the LCD
{
const juce::Colour background (0xff232427), panel (0xff2d2f33), text (0xffecedee), muted (0xff9da0a4);
const juce::Colour rule (0xff3a3c40), accent (0xfff2913a);
const juce::Colour keyTop (0xff3b3e42), keyBottom (0xff2d2f33), keyBorder (0xff111214), keyShadow (0xff0c0d0e);
const juce::Colour keyText (0xffd5d7da), ledOff (0xff4a4c50);
const juce::Colour lcdBg (0xff222325), lcdText (0xfff59a45), lcdBright (0xffffb466), lcdDim (0xffa88f74);
}

constexpr int topBar = layout::kBarHeight;
constexpr int faceBottom = layout::kBarHeight + layout::kFaceHeight;
constexpr int junctionBottom = faceBottom + layout::kJunctionHeight;
constexpr int interfaceBottom = junctionBottom + layout::kInterfaceHeight;
const juce::Rectangle<int> lcdArea (226, 6, 560, 28);
constexpr int presetBoxWidth = 236, firstUserPresetId = 1000;

enum class Face { sans, bold, display, mono };

juce::Font uiFont (float size, Face face = Face::bold, float kerning = 0.0f)
{
    using namespace contenu::brand;
    const auto tf = face == Face::sans ? sans() : face == Face::display ? display() : face == Face::mono ? mono() : sansBold();
    return juce::Font (juce::FontOptions (tf).withHeight (size)).withExtraKerningFactor (kerning);
}

// The type number on the panel: Passion One, a heavy block letter (SIL Open Font License).
struct ModelTypeface { juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (FontData::PassionOneBold_ttf, (size_t) FontData::PassionOneBold_ttfSize); };
juce::Font modelFont (float size, float kerning = 0.0f)
{
    return juce::Font (juce::FontOptions (juce::SharedResourcePointer<ModelTypeface>()->face).withHeight (size)).withExtraKerningFactor (kerning);
}

// The panel's lettering: a medium-weight grotesque, a little narrow.
juce::Font legendFont (float size) { return uiFont (size, Face::bold, 0.02f).withHorizontalScale (0.86f); }

void softShadow (juce::Graphics& g, juce::Rectangle<float> area, float alpha)
{
    juce::ColourGradient grad (juce::Colours::black.withAlpha (alpha), area.getCentreX(), area.getCentreY(),
                               juce::Colours::transparentBlack, area.getRight(), area.getCentreY(), true);
    grad.addColour (0.55, juce::Colours::black.withAlpha (alpha * 0.7f));
    g.setGradientFill (grad);
    g.fillEllipse (area);
}

juce::Rectangle<float> circle (juce::Point<float> c, float r) { return juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c); }
juce::Point<float> pt (layout::Point p) { return { p.x, p.y }; }

// The panel's 0 is at seven o'clock, 10 at five o'clock.
float knobAngle (float value01) { return (-150.0f + 300.0f * value01) * kPi / 180.0f; }
float scaleAngle (int position) { return (-45.0f + 30.0f * (float) position) * kPi / 180.0f; }

// ---- Textures. Software images on purpose: a static image of the native (Direct2D) type keeps the graphics
// devices alive until the DLL unloads, and Cubase then hangs on Quit.
juce::Image speckle (int w, int h, int seed, float lightAlpha, float darkAlpha, float density)
{
    juce::Image img (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    juce::Image::BitmapData data (img, juce::Image::BitmapData::writeOnly);
    juce::Random rng (seed);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            if (rng.nextFloat() > density) continue;
            const float v = rng.nextFloat() + rng.nextFloat() - 1.0f;
            data.setPixelColour (x, y, v > 0.0f ? juce::Colours::white.withAlpha (v * v * lightAlpha) : juce::Colours::black.withAlpha (v * v * darkAlpha));
        }
    return img;
}
const juce::Image& fineGrain()   { static const juce::Image i = speckle (256, 256, 50, 0.16f, 0.55f, 1.0f); return i; }
const juce::Image& knobStipple() { static const juce::Image i = speckle (128, 128, 7, 0.13f, 0.45f, 0.85f); return i; }
const juce::Image& metalPitting(){ static const juce::Image i = speckle (96, 96, 19, 0.5f, 0.6f, 0.35f); return i; }

// Cloudy unevenness of old paint: coarse noise, drawn much enlarged so it blurs into soft blotches.
void mottle (juce::Graphics& g, juce::Rectangle<float> area, int seed, float alpha, float cell)
{
    const int w = juce::jmax (2, juce::roundToInt (area.getWidth() / cell)), h = juce::jmax (2, juce::roundToInt (area.getHeight() / cell));
    const auto img = speckle (w, h, seed, 1.0f, 1.0f, 1.0f);
    g.saveState();
    g.reduceClipRegion (area.toNearestInt());
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.setOpacity (alpha);
    g.drawImage (img, area.expanded (cell), juce::RectanglePlacement::stretchToFit);
    g.restoreState();
}

// A matte black knob from straight ahead: flared skirt, ribbed barrel, a slightly domed top with the
// moulding's stipple, and the white line that runs over the top, down the barrel and onto the skirt.
void drawKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle)
{
    // cast shadow: the light comes from above and a little left
    softShadow (g, circle (c, r * 1.75f).translated (r * 0.22f, r * 0.62f), 0.55f);
    softShadow (g, circle (c, r * 1.22f).translated (r * 0.06f, r * 0.20f), 0.85f);

    // skirt: smooth, semi-gloss, darker towards the bottom right
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3d40), c.x - r * 0.55f, c.y - r * 0.95f, juce::Colour (0xff050506), c.x + r * 0.45f, c.y + r * 0.95f, false));
    g.fillEllipse (circle (c, r));
    {
        juce::Path arc;   // the shoulder catches the light
        arc.addCentredArc (c.x, c.y, r * 0.92f, r * 0.92f, 0.0f, -2.05f, -0.15f, true);
        g.setColour (juce::Colours::white.withAlpha (0.20f));
        g.strokePath (arc, juce::PathStrokeType (r * 0.07f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path low;
        low.addCentredArc (c.x, c.y, r * 0.95f, r * 0.95f, 0.0f, 1.6f, 2.7f, true);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.strokePath (low, juce::PathStrokeType (r * 0.05f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (juce::Colours::black.withAlpha (0.9f));
    g.drawEllipse (circle (c, r), 0.8f);

    // barrel: its ribs show as a ring of fine notches around the top
    const auto top = juce::Point<float> (c.x, c.y - r * 0.05f);
    const float rb = r * 0.76f, rt = r * 0.63f;
    softShadow (g, circle (top, rb * 1.22f).translated (rb * 0.08f, rb * 0.24f), 0.8f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2e2f31), top.x - rb * 0.6f, top.y - rb, juce::Colour (0xff060607), top.x + rb * 0.5f, top.y + rb, false));
    g.fillEllipse (circle (top, rb));
    const int ribs = r > 24.0f ? 44 : 34;
    for (int i = 0; i < ribs; ++i)
    {
        const float a = angle + (float) i * juce::MathConstants<float>::twoPi / (float) ribs;
        const juce::Point<float> d (std::sin (a), -std::cos (a));
        const float lit = juce::jmax (0.0f, -d.x * 0.6f - d.y * 0.8f);          // facing the light
        g.setColour (juce::Colours::white.withAlpha (0.05f + 0.22f * lit));
        g.drawLine ({ top + d * (rt * 1.01f), top + d * (rb * 0.985f) }, r * 0.035f);
        const float a2 = a + juce::MathConstants<float>::pi / (float) ribs;
        const juce::Point<float> d2 (std::sin (a2), -std::cos (a2));
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawLine ({ top + d2 * (rt * 1.01f), top + d2 * (rb * 0.985f) }, r * 0.04f);
    }
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawEllipse (circle (top, rb), 0.7f);

    // top: a shallow dome, matte, stippled
    {
        juce::ColourGradient dome (juce::Colour (0xff5a5b5e), top.x - rt * 0.35f, top.y - rt * 0.45f, juce::Colour (0xff1b1b1d), top.x + rt * 0.9f, top.y + rt * 0.95f, true);
        dome.addColour (0.45, juce::Colour (0xff3a3b3d));
        g.setGradientFill (dome);
        g.fillEllipse (circle (top, rt));
        juce::Path clip; clip.addEllipse (circle (top, rt));
        g.saveState();
        g.reduceClipRegion (clip);
        g.addTransform (juce::AffineTransform::scale (0.5f));
        g.setTiledImageFill (knobStipple(), juce::roundToInt (c.x * 2.0f), juce::roundToInt (c.y * 2.0f), 1.0f);
        g.fillEllipse (circle (top * 2.0f, rt * 2.0f));
        g.restoreState();
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.drawEllipse (circle (top, rt), 0.9f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        juce::Path rim; rim.addCentredArc (top.x, top.y, rt - 1.0f, rt - 1.0f, 0.0f, -2.2f, 0.2f, true);
        g.strokePath (rim, juce::PathStrokeType (0.8f));
    }

    // the pointer line: paint, a little worn at its ends
    const juce::Point<float> dir (std::sin (angle), -std::cos (angle));
    const float w = juce::jmax (1.5f, r * 0.115f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawLine ({ top + dir * (rt * 0.10f) + juce::Point<float> (0.5f, 0.8f), top + dir * (rt * 0.98f) + juce::Point<float> (0.5f, 0.8f) }, w);
    g.setColour (juce::Colour (0xffeeede6));
    g.drawLine ({ top + dir * (rt * 0.10f), top + dir * (rt * 0.98f) }, w);
    g.setColour (juce::Colour (0xffbdbcb6));
    g.drawLine ({ top + dir * (rt * 1.02f), top + dir * (rb * 0.99f) }, w * 0.9f);
    g.setColour (juce::Colour (0xffd3d2cc));
    g.drawLine ({ c + dir * (r * 0.80f), c + dir * (r * 0.985f) }, w * 0.9f);
}

// A quarter-inch socket: a polished nickel nut, the threaded bush and the hole. Nickel plate mirrors the
// room: the flats towards the light are near white, the others show the dark side, with a hard line between.
// Each one has aged a little differently.
void drawJack (juce::Graphics& g, juce::Point<float> c, int seed)
{
    const float r = layout::kJackRadius;
    juce::Random rng (seed * 7919 + 13);
    const float age = rng.nextFloat();                         // 0 bright, 1 tarnished
    const juce::Colour tint = juce::Colour (0xff6f675a).withAlpha (0.02f + 0.10f * age);

    // the nut sits on the paint: a tight dark ring, and a soft shadow below
    softShadow (g, circle (c, r * 1.75f).translated (1.5f, 4.5f), 0.55f);
    softShadow (g, circle (c, r * 1.32f).translated (0.3f, 1.2f), 0.9f);

    juce::Path nut;
    const float turn = (float) ((seed * 37) % 60) * kPi / 180.0f, rc = r / 0.866f;
    for (int i = 0; i < 6; ++i)
    {
        const float a = turn + (float) i * kPi / 3.0f;
        const juce::Point<float> p (c.x + rc * std::cos (a), c.y + rc * std::sin (a));
        if (i == 0) nut.startNewSubPath (p); else nut.lineTo (p);
    }
    nut.closeSubPath();
    const auto hex = nut.createPathWithRoundedCorners (2.0f);
    // the top face: sky above, a dark horizon, the bench below
    juce::ColourGradient metal (juce::Colour (0xfffbfbf9), c.x - r * 0.75f, c.y - r * 1.05f, juce::Colour (0xff4a4b4f), c.x + r * 0.75f, c.y + r * 1.05f, false);
    metal.addColour (0.34, juce::Colour (0xffd9dadb));
    metal.addColour (0.47, juce::Colour (0xff9fa0a3));
    metal.addColour (0.53, juce::Colour (0xff56575b));
    metal.addColour (0.68, juce::Colour (0xffa9aaac));
    metal.addColour (0.86, juce::Colour (0xff77787b));
    g.setGradientFill (metal);
    g.fillPath (hex);
    // the chamfered corners: each one faces the light differently, and mirrors it hard
    for (int i = 0; i < 6; ++i)
    {
        const float a0 = turn + (float) i * kPi / 3.0f, a1 = a0 + kPi / 3.0f, am = (a0 + a1) * 0.5f;
        juce::Path flat;
        flat.startNewSubPath (c.x + rc * std::cos (a0), c.y + rc * std::sin (a0));
        flat.lineTo (c.x + rc * std::cos (a1), c.y + rc * std::sin (a1));
        flat.lineTo (c.x + r * 0.84f * std::cos (a1), c.y + r * 0.84f * std::sin (a1));
        flat.lineTo (c.x + r * 0.84f * std::cos (a0), c.y + r * 0.84f * std::sin (a0));
        flat.closeSubPath();
        const float lit = -std::cos (am) * 0.45f - std::sin (am) * 0.75f;      // -1 away from the light, +1 towards it
        g.setColour (lit > 0.0f ? juce::Colours::white.withAlpha (juce::jmin (0.85f, 0.75f * lit)) : juce::Colours::black.withAlpha (juce::jmin (0.6f, -0.62f * lit)));
        g.fillPath (flat);
    }
    g.saveState();
    g.reduceClipRegion (hex);
    {
        // the circular chamfer of the nut's face: a bright line towards the light, a dark one away from it
        juce::Path hi, lo;
        hi.addCentredArc (c.x, c.y, r * 0.955f, r * 0.955f, 0.0f, -2.25f, 0.15f, true);
        lo.addCentredArc (c.x, c.y, r * 0.955f, r * 0.955f, 0.0f, 0.9f, 3.3f, true);
        g.setColour (juce::Colours::white.withAlpha (0.80f - 0.25f * age));
        g.strokePath (hi, juce::PathStrokeType (r * 0.075f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        g.strokePath (lo, juce::PathStrokeType (r * 0.07f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // a window's reflection across the face
        juce::Path streak;
        streak.addCentredArc (c.x - r * 0.10f, c.y - r * 0.12f, r * 0.84f, r * 0.84f, 0.0f, -1.45f, -0.55f, true);
        g.setColour (juce::Colours::white.withAlpha (0.55f - 0.25f * age));
        g.strokePath (streak, juce::PathStrokeType (r * 0.10f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (tint);
    g.fillPath (hex);
    g.addTransform (juce::AffineTransform::scale (0.5f));
    g.setTiledImageFill (metalPitting(), seed * 13, seed * 29, 0.06f + 0.30f * age);
    g.fillRect (circle (c * 2.0f, rc * 2.0f));
    g.restoreState();
    g.setColour (juce::Colours::black.withAlpha (0.75f));
    g.strokePath (hex, juce::PathStrokeType (0.8f));

    // the bush's collar, turned: the tool marks throw the light back in two opposite fans
    {
        const float rr = r * 0.78f;
        g.setColour (juce::Colour (0xff8d8e91));
        g.fillEllipse (circle (c, rr));
        constexpr int slices = 40;
        for (int i = 0; i < slices; ++i)
        {
            const float a0 = (float) i * 2.0f * kPi / slices, a1 = a0 + 2.0f * kPi / slices + 0.02f, am = (a0 + a1) * 0.5f;
            const float fan = std::pow (std::abs (std::cos (am + 0.95f)), 5.0f);      // bright along the light's axis
            const float side = 0.5f - 0.5f * std::sin (am + 0.6f);                      // the lit side a little stronger
            const float v = 0.34f + 0.66f * fan * (0.72f + 0.28f * side);
            juce::Path pie;
            pie.startNewSubPath (c);
            pie.lineTo (c.x + rr * std::cos (a0), c.y + rr * std::sin (a0));
            pie.lineTo (c.x + rr * std::cos (a1), c.y + rr * std::sin (a1));
            pie.closeSubPath();
            g.setColour (juce::Colour::fromFloatRGBA (v, v, v * 1.01f, 1.0f));
            g.fillPath (pie);
        }
        g.setColour (tint);
        g.fillEllipse (circle (c, rr));
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawEllipse (circle (c, rr), 0.8f);
        g.setColour (juce::Colours::black.withAlpha (0.14f));
        g.drawEllipse (circle (c, r * 0.70f), 0.5f);
    }
    // the pale inner sleeve
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2efe4), c.x - r * 0.35f, c.y - r * 0.5f, juce::Colour (0xff85837b), c.x + r * 0.45f, c.y + r * 0.6f, false));
    g.fillEllipse (circle (c, r * 0.61f));
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (circle (c, r * 0.61f), 0.6f);
    // the hole: black, with the far wall of the sleeve catching a little light at the bottom
    g.setColour (juce::Colour (0xff050505));
    g.fillEllipse (circle (c, r * 0.45f));
    {
        juce::Path glint;
        glint.addCentredArc (c.x, c.y, r * 0.38f, r * 0.38f, 0.0f, 2.2f, 4.0f, true);
        g.setColour (juce::Colour (0xffb9b4a2).withAlpha (0.28f));
        g.strokePath (glint, juce::PathStrokeType (r * 0.07f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    {
        juce::Path inner;   // shadow of the rim falling into the hole
        inner.addCentredArc (c.x, c.y, r * 0.43f, r * 0.43f, 0.0f, -1.5f, 1.2f, true);
        g.strokePath (inner, juce::PathStrokeType (r * 0.06f));
    }
}

// The rubber plugs over the trimmer holes.
void drawHolePlug (juce::Graphics& g, juce::Point<float> c)
{
    softShadow (g, circle (c, 9.0f).translated (0.6f, 1.6f), 0.6f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff232426), c.x - 3.0f, c.y - 4.0f, juce::Colour (0xff0b0b0c), c.x + 4.0f, c.y + 5.0f, true));
    g.fillEllipse (circle (c, 6.2f));
    g.setColour (juce::Colours::black);
    g.drawEllipse (circle (c, 6.2f), 0.7f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    juce::Path rim; rim.addCentredArc (c.x, c.y, 5.2f, 5.2f, 0.0f, -2.2f, -0.2f, true);
    g.strokePath (rim, juce::PathStrokeType (0.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// A black cross-head screw, countersunk in a cup.
void drawScrew (juce::Graphics& g, juce::Point<float> c, int seed)
{
    softShadow (g, circle (c, 8.5f).translated (0.5f, 1.4f), 0.6f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4b4e), c.x - 3.0f, c.y - 4.0f, juce::Colour (0xff0c0c0d), c.x + 4.0f, c.y + 5.0f, false));
    g.fillEllipse (circle (c, 5.6f));
    g.setColour (juce::Colours::black);
    g.drawEllipse (circle (c, 5.6f), 0.7f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a1a1b), c.x, c.y - 4.0f, juce::Colour (0xff3a3b3d), c.x, c.y + 4.0f, false));
    g.fillEllipse (circle (c, 3.9f));
    const float a = (float) ((seed * 53) % 90) * kPi / 180.0f;
    for (int i = 0; i < 2; ++i)
    {
        const float b = a + (float) i * kPi * 0.5f;
        const juce::Point<float> d (std::cos (b) * 3.0f, std::sin (b) * 3.0f);
        g.setColour (juce::Colours::black);
        g.drawLine ({ c - d, c + d }, 1.3f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawLine ({ c - d + juce::Point<float> (0.4f, 0.6f), c + d + juce::Point<float> (0.4f, 0.6f) }, 0.5f);
    }
}

void drawLamp (juce::Graphics& g, juce::Point<float> c, bool on)
{
    // a small red LED standing in its hole
    if (on)
    {
        juce::ColourGradient halo (lampRed.withAlpha (0.6f), c.x, c.y, lampRed.withAlpha (0.0f), c.x + 14.0f, c.y, true);
        halo.addColour (0.35, lampRed.withAlpha (0.22f));
        g.setGradientFill (halo);
        g.fillEllipse (circle (c, 14.0f));
    }
    g.setColour (juce::Colour (0xff050505));
    g.fillEllipse (circle (c, 4.0f));
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawEllipse (circle (c.translated (0.0f, 0.5f), 4.0f), 0.6f);
    juce::ColourGradient dome (on ? juce::Colour (0xffffd0c0) : juce::Colour (0xff7a2a24), c.x - 0.9f, c.y - 1.1f,
                               on ? juce::Colour (0xffd81f14) : juce::Colour (0xff2a0c0a), c.x + 2.8f, c.y + 2.8f, true);
    if (on) dome.addColour (0.4, lampRed);
    g.setGradientFill (dome);
    g.fillEllipse (circle (c, 3.0f));
    g.setColour (juce::Colours::white.withAlpha (on ? 0.7f : 0.3f));
    g.fillEllipse (c.x - 1.6f, c.y - 1.9f, 1.5f, 1.1f);
}
void legendText (juce::Graphics& g, const juce::String& text, float cx, float cy, float size = 8.2f,
                 juce::Justification just = juce::Justification::centred)
{
    g.setColour (legend);
    g.setFont (legendFont (size));
    const juce::Rectangle<float> area (just == juce::Justification::centred ? cx - 80.0f : cx, cy - 8.0f, 160.0f, 16.0f);
    g.drawText (text, area, just == juce::Justification::centred ? juce::Justification::centred : juce::Justification::centredLeft, false);
}

// The small drawings beside the jacks.
void drawGlyph (juce::Graphics& g, layout::Glyph glyph, float cx, float cy)
{
    using namespace layout;
    juce::Path p;
    const float h = 3.6f;
    auto zeroV = [&g] (float x, float y) { g.setFont (legendFont (5.6f)); g.drawText ("0V", juce::Rectangle<float> (x, y - 4.0f, 14.0f, 8.0f), juce::Justification::centredLeft, false); };
    g.setColour (legend);
    switch (glyph)
    {
        case tri:      p.startNewSubPath (cx - 6, cy + h); p.lineTo (cx, cy - h); p.lineTo (cx + 6, cy + h); break;
        case sawDown:  p.startNewSubPath (cx - 5, cy + h); p.lineTo (cx - 5, cy - h); p.lineTo (cx + 6, cy + h); break;
        case sawUp:    p.startNewSubPath (cx - 6, cy + h); p.lineTo (cx + 5, cy - h); p.lineTo (cx + 5, cy + h); break;
        case pulse:
            p.startNewSubPath (cx - 15, cy + h); p.lineTo (cx - 15, cy - h); p.lineTo (cx - 9, cy - h); p.lineTo (cx - 9, cy + h); p.lineTo (cx - 4, cy + h);
            p.startNewSubPath (cx + 4, cy + h); p.lineTo (cx + 4, cy - h); p.lineTo (cx + 7, cy - h); p.lineTo (cx + 7, cy + h); p.lineTo (cx + 15, cy + h);
            g.fillRect (cx - 2.5f, cy - 0.5f, 5.0f, 1.0f);
            break;
        case env1: case env2:
            p.startNewSubPath (cx - 13, cy + h); p.lineTo (cx - 8, cy - h); p.lineTo (cx - 3, cy - 0.5f); p.lineTo (cx + 3, cy - 0.5f); p.lineTo (cx + 7, cy + h);
            zeroV (cx + 8.5f, glyph == env1 ? cy + h - 0.5f : cy - h + 0.5f);
            break;
        case env3:
            p.startNewSubPath (cx - 13, cy - h); p.lineTo (cx - 8, cy + h); p.lineTo (cx - 3, cy + 0.5f); p.lineTo (cx + 3, cy + 0.5f); p.lineTo (cx + 7, cy - h);
            zeroV (cx + 8.5f, cy + h - 0.5f);
            break;
        case gnd:
            p.startNewSubPath (cx - 13, cy - h + 1); p.lineTo (cx - 6, cy - h + 1); p.lineTo (cx - 6, cy + h - 1); p.lineTo (cx - 1, cy + h - 1);
            { juce::Path head; head.addTriangle (cx - 8.2f, cy - 0.5f, cx - 3.8f, cy - 0.5f, cx - 6.0f, cy + 2.6f); g.fillPath (head); }
            g.setFont (legendFont (5.8f));
            g.drawText ("GND", juce::Rectangle<float> (cx, cy - 1.0f, 20.0f, 8.0f), juce::Justification::centredLeft, false);
            break;
        case pinkWave:
            p.startNewSubPath (cx - 9, cy + 1); p.lineTo (cx - 5, cy + 1); p.cubicTo (cx - 3, cy - 5, cx - 1, cy - 5, cx + 1, cy + 1);
            p.cubicTo (cx + 3, cy + 6, cx + 5, cy + 6, cx + 7, cy); p.lineTo (cx + 10, cy);
            break;
        case whiteWave:
            p.startNewSubPath (cx - 10, cy + 1);
            for (int i = 0; i < 9; ++i) p.lineTo (cx - 8 + (float) i * 2.1f, cy + ((i % 2) == 0 ? -1.0f : 1.0f) * (1.5f + (float) ((i * 7) % 3)));
            p.lineTo (cx + 10, cy + 1);
            break;
        default: return;
    }
    g.strokePath (p, juce::PathStrokeType (1.1f, juce::PathStrokeType::mitered));
}

juce::String jackName (int jack)
{
    static const char* const module[] = { "vco", "VCO", "vcf", "VCF", "vca", "VCA", "eg1", "EG-1", "eg2", "EG-2", "mg", "MG", "add", "ADD AMP", "vs", "VS",
                                          "itg", "INTEGRATOR", "inv", "INVERTER", "mvca", "MOD VCA", "rm", "RING MOD", "vm", "VOLTMETER", "trigsw", "TRIG SW",
                                          "sh", "S/H", "ng", "NOISE", "div", "DIVIDER", "aamp", "AUDIO AMP", "hp", "HP AMP", "junc", "JUNCTION", "kbd", "KBD",
                                          "ext", "EXT", "amp", "AMP" };
    static const char* const part[] = { "hzv", "Hz/V", "octv", "OCT/V", "freqa", "FREQ A", "freqb", "FREQ B", "pwm", "PWM", "tri", "TRIANGLE", "saw", "SAWTOOTH",
                                        "pulse", "PULSE", "in", "IN", "fcm", "CUTOFF FREQ", "out", "OUT", "cv", "CONTROL IN", "trig", "TRIG", "out1", "OUT 1",
                                        "out2", "OUT 2", "out3", "OUT 3", "dtrig", "DELAY TRIG OUT", "freq", "FREQ", "sawdn", "SAW DOWN", "sawup", "SAW UP",
                                        "in1", "CH-1 IN", "in2", "CH-2 IN", "in3", "CH-3 IN", "a", "A IN", "b", "B IN", "ac", "AC IN", "dc", "DC IN",
                                        "clockin", "EXT CLOCK IN", "clockout", "CLOCK OUT", "pink", "PINK", "white", "WHITE", "2", "/2", "4", "/4",
                                        "env", "ENV OUT", "wheel", "WHEEL" };
    const juce::String id (ms50::jackInfo (jack).id);
    auto m = id.upToFirstOccurrenceOf (".", false, false), p = id.fromFirstOccurrenceOf (".", false, false);
    juce::String mm = m.toUpperCase(), pp = p.toUpperCase();
    for (size_t i = 0; i + 1 < std::size (module); i += 2) if (m == module[i]) mm = module[i + 1];
    for (size_t i = 0; i + 1 < std::size (part); i += 2) if (p == part[i]) pp = part[i + 1];
    if (jack == ms50::jAmpIn) return "AMP (to the host)";
    if (jack == ms50::jExtOut) return "EXT IN (side-chain left)";
    if (jack == ms50::jExtTrig) return "EXT TRIG (side-chain right)";
    if (jack == ms50::jExtB) return "EXT B (side-chain 2 left)";
    if (jack == ms50::jExtC) return "EXT C (side-chain 2 right)";
    return mm + " " + pp;
}

//==============================================================================
// A Contenu deck key: small hardware key, optional LED.
class DeckKey : public juce::Component
{
public:
    enum Kind { caption, plain, previous, next, menu, gear };
    DeckKey (Kind k, juce::String t = {}) : kind (k), label (std::move (t)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void setLit (bool on) { if (lit != on) { lit = on; repaint(); } }
    std::function<void()> onClick;

    void paint (juce::Graphics& g) override
    {
        if (kind == menu)
        {
            g.setColour (cn::text.withAlpha (down ? 0.9f : 0.6f));
            for (int i = 0; i < 3; ++i)
                g.fillRoundedRectangle (5.0f, 5.0f + (float) i * 5.5f, (float) getWidth() - 10.0f, 2.2f, 1.0f);
            return;
        }
        auto face = getLocalBounds().toFloat().reduced (1.0f).withTrimmedBottom (2.0f);
        g.setColour (cn::keyShadow);
        g.fillRoundedRectangle (face.translated (0.0f, 2.0f), 5.0f);
        if (down) face = face.translated (0.0f, 1.0f);
        g.setGradientFill (juce::ColourGradient (cn::keyTop, 0.0f, face.getY(), cn::keyBottom, 0.0f, face.getBottom(), false));
        g.fillRoundedRectangle (face, 5.0f);
        g.setColour (cn::keyBorder);
        g.drawRoundedRectangle (face, 5.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawLine (face.getX() + 5.0f, face.getY() + 1.2f, face.getRight() - 5.0f, face.getY() + 1.2f, 1.0f);

        if (kind == plain)
        {
            g.setColour (cn::keyText);
            g.setFont (uiFont (10.5f, Face::bold, 0.08f));
            g.drawText (label, face, juce::Justification::centred);
        }
        else if (kind == caption)
        {
            const auto led = juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ face.getX() + 11.0f, face.getCentreY() });
            if (lit) { g.setColour (cn::accent.withAlpha (0.3f)); g.fillEllipse (led.expanded (3.0f)); }
            g.setColour (lit ? cn::accent : cn::ledOff);
            g.fillEllipse (led);
            g.setColour (cn::keyText);
            g.setFont (uiFont (10.5f, Face::bold, 0.08f));
            g.drawText (label, face.withTrimmedLeft (18.0f), juce::Justification::centred);
        }
        else if (kind == gear)
        {
            const auto c = face.getCentre();
            juce::Path cog;
            const int teeth = 8;
            for (int i = 0; i < teeth * 4; ++i)
            {
                const float a = (float) i / (float) (teeth * 4) * juce::MathConstants<float>::twoPi - 0.2f;
                const float radius = (i % 4) < 2 ? 7.2f : 5.2f;
                const juce::Point<float> p (c.x + radius * std::sin (a), c.y - radius * std::cos (a));
                if (i == 0) cog.startNewSubPath (p); else cog.lineTo (p);
            }
            cog.closeSubPath();
            cog.addEllipse (c.x - 2.4f, c.y - 2.4f, 4.8f, 4.8f);
            cog.setUsingNonZeroWinding (false);
            g.setColour (lit ? cn::accent : cn::keyText);
            g.fillPath (cog);
        }
        else
        {
            const auto c = face.getCentre();
            const float d = kind == previous ? -1.0f : 1.0f;
            juce::Path p;
            p.addTriangle (c.x + d * 4.0f, c.y, c.x - d * 3.0f, c.y - 4.5f, c.x - d * 3.0f, c.y + 4.5f);
            g.setColour (cn::keyText);
            g.fillPath (p);
        }
    }

    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        down = false; repaint();
        if (contains (e.getPosition()) && onClick) onClick();
    }

private:
    Kind kind;
    juce::String label;
    bool lit = false, down = false;
};

// The preset box in the LCD: amber text, a small arrow, the kit's menu.
class LcdLook : public juce::LookAndFeel_V4
{
public:
    LcdLook() { setColour (juce::ComboBox::textColourId, cn::lcdBright); }
    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox&) override
    {
        juce::Path arrow;
        const float cx = (float) width - 9.0f, cy = (float) height * 0.5f;
        arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour (cn::lcdDim);
        g.fillPath (arrow);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (13.5f, Face::mono); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (0, 0, box.getWidth() - 18, box.getHeight());
        label.setFont (getComboBoxFont (box));
    }
};

//==============================================================================
// Settings that are not on the instrument's panel: one row per parameter (Contenu settings standard).
class SettingRow : public juce::Component
{
public:
    SettingRow (juce::RangedAudioParameter& p, juce::String n, juce::LookAndFeel& menus)
        : param (p), name (std::move (n)), menuLook (menus),
          isChoice (dynamic_cast<juce::AudioParameterChoice*> (&p) != nullptr), isSwitch (dynamic_cast<juce::AudioParameterBool*> (&p) != nullptr),
          bipolar (p.getNormalisableRange().start < 0.0f && ! isChoice && ! isSwitch),
          attachment (p, [this] (float v) { value = v; repaint(); })
    {
        attachment.sendInitialUpdate();
        setMouseCursor (isChoice || isSwitch ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (14.0f, 0.0f);
        const float norm = param.convertTo0to1 (value);
        g.setColour (cn::text);
        g.setFont (uiFont (9.5f, Face::bold, 0.1f));
        g.drawText (name, r.withTrimmedBottom (5.0f), juce::Justification::centredLeft);
        g.setColour (isSwitch && norm < 0.5f ? cn::muted : cn::lcdBright);
        g.setFont (uiFont (11.5f, Face::mono));
        g.drawText (param.getText (norm, 24).toUpperCase(), r.withTrimmedBottom (5.0f), juce::Justification::centredRight);
        const auto track = juce::Rectangle<float> (r.getX(), r.getBottom() - 6.0f, r.getWidth(), 2.0f);
        g.setColour (cn::rule);
        g.fillRoundedRectangle (track, 1.0f);
        if (isChoice || isSwitch) return;
        g.setColour (cn::accent);
        if (bipolar)
        {
            // from the centre mark outwards
            const float zero = param.convertTo0to1 (0.0f), x0 = track.getX() + track.getWidth() * juce::jmin (zero, norm);
            g.fillRoundedRectangle (x0, track.getY(), track.getWidth() * std::abs (norm - zero), 2.0f, 1.0f);
            g.setColour (cn::muted);
            g.fillRect (track.getX() + track.getWidth() * zero - 0.5f, track.getY() - 2.0f, 1.0f, 6.0f);
        }
        else g.fillRoundedRectangle (track.withWidth (track.getWidth() * norm), 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (isSwitch) attachment.setValueAsCompleteGesture (value > 0.5f ? 0.0f : 1.0f);
        else if (isChoice)
        {
            juce::PopupMenu menu;
            menu.setLookAndFeel (&menuLook);
            const auto& choices = static_cast<juce::AudioParameterChoice&> (param).choices;
            for (int i = 0; i < choices.size(); ++i)
                menu.addItem (i + 1, choices[i], true, i == juce::roundToInt (value));
            juce::Component::SafePointer<SettingRow> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (140),
                                [safe] (int result) { if (result > 0 && safe != nullptr) safe->attachment.setValueAsCompleteGesture ((float) (result - 1)); });
        }
        else
        {
            startNorm = param.convertTo0to1 (value);
            lastX = e.position.x;
            attachment.beginGesture();
            dragging = true;
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        startNorm = juce::jlimit (0.0f, 1.0f, startNorm + (e.position.x - lastX) / juce::jmax (1.0f, (float) getWidth() - 28.0f) * (e.mods.isShiftDown() ? 0.125f : 1.0f));
        lastX = e.position.x;
        attachment.setValueAsPartOfGesture (param.convertFrom0to1 (startNorm));
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging) attachment.endGesture();
        dragging = false;
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (! isChoice && ! isSwitch)
            attachment.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue()));
    }

private:
    juce::RangedAudioParameter& param;
    juce::String name;
    juce::LookAndFeel& menuLook;
    bool isChoice, isSwitch, bipolar, dragging = false;
    float value = 0.0f, startNorm = 0.0f, lastX = 0.0f;
    juce::ParameterAttachment attachment;
};

class SettingsSheet : public juce::Component
{
public:
    SettingsSheet (Ms50Processor& p, juce::LookAndFeel& menus)
    {
        setComponentID ("settings");
        int y = 34;
        const auto heading = [this, &y] (const char* text) { y += headings.isEmpty() ? 0 : 8; headings.add ({ text, y }); y += 26; };
        const auto row = [this, &p, &menus, &y] (const char* id, const char* name)
        {
            auto* r = rows.add (new SettingRow (*p.apvts.getParameter (id), name, menus));
            r->setBounds (0, y, width, 26);
            addAndMakeVisible (r);
            y += 26;
        };
        heading ("THIS PROGRAM");
        row (ids::keysTrig, "KEYS PRESS TRIG SWITCH");
        heading ("INSTRUMENT");
        row (ids::volume, "VOLUME");
        row (ids::bendRange, "BEND RANGE");
        row (ids::tune, "MASTER TUNE");
        row (ids::drift, "DRIFT");
        row (ids::priority, "NOTE PRIORITY");
        row (ids::retrigger, "RETRIGGER");
        setSize (width, y + 8);
    }

    std::function<void()> onClose;
    static constexpr int width = 296;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (cn::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (cn::keyBorder);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (cn::text);
        g.setFont (uiFont (12.0f, Face::display, 0.24f));
        g.drawText ("SETTINGS", juce::Rectangle<float> (14.0f, 0.0f, 200.0f, 32.0f), juce::Justification::centredLeft);
        g.setColour (cn::muted);
        g.drawLine (r.getRight() - 22.0f, 12.0f, r.getRight() - 14.0f, 20.0f, 1.4f);
        g.drawLine (r.getRight() - 22.0f, 20.0f, r.getRight() - 14.0f, 12.0f, 1.4f);
        for (const auto& h : headings)
        {
            g.setColour (cn::accent);
            g.setFont (uiFont (10.5f, Face::bold, 0.16f));
            g.drawText (h.text, juce::Rectangle<float> (14.0f, (float) h.y, 200.0f, 20.0f), juce::Justification::centredLeft);
            g.setColour (cn::accent.withAlpha (0.35f));
            g.fillRect (14.0f, (float) h.y + 21.0f, r.getWidth() - 28.0f, 1.0f);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.position.x > (float) getWidth() - 32.0f && e.position.y < 32.0f && onClose) onClose();
    }

private:
    struct Heading { const char* text; int y; };
    juce::Array<Heading> headings;
    juce::OwnedArray<SettingRow> rows;
};
} // namespace

//==============================================================================
class Ms50Editor::Panel : public juce::Component
{
public:
    Panel (Ms50Processor& p, juce::LookAndFeel& menus)
        : proc (p), menuLook (menus), keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard), sheet (p, menus),
          scaleAttachment (*p.apvts.getParameter (ids::scale), [this] (float v) { scalePos = juce::roundToInt (v); if (ready) { showValue (ids::scale); repaint(); } }),
          trigAttachment (*p.apvts.getParameter (ids::trig), [this] (float v) { trigDown = v > 0.5f; if (ready) repaint(); })
    {
        setOpaque (true);
        for (int k = 0; k < ms50::kNumKnobs; ++k)
        {
            knobAttachments.add (new juce::ParameterAttachment (*p.apvts.getParameter (ids::knob[k]), [this, k] (float v)
            {
                knobValue[k] = v;
                if (ready) { showValue (ids::knob[k]); repaint(); }
            }));
            knobAttachments.getLast()->sendInitialUpdate();
        }
        scaleAttachment.sendInitialUpdate();
        trigAttachment.sendInitialUpdate();
        patch = proc.getPatch();
        patchSeen = proc.patchSerial.load();

        presets.setLookAndFeel (&lcdLook);
        refreshPresets();
        presets.onChange = [this]
        {
            const int id = presets.getSelectedId();
            if (id >= firstUserPresetId) proc.loadUserPreset (presets.getText());
            else if (id > 0) proc.setCurrentProgram (id - 1);
            readout = {}; repaint();
        };
        presets.setBounds (lcdArea.getX() + 10, lcdArea.getY() + 1, presetBoxWidth, lcdArea.getHeight() - 2);
        addAndMakeVisible (presets);

        previousKey.setBounds (156, 6, 30, 28);
        nextKey.setBounds (188, 6, 30, 28);
        previousKey.onClick = [this] { stepPreset (-1); };
        nextKey.onClick = [this] { stepPreset (1); };
        addAndMakeVisible (previousKey);
        addAndMakeVisible (nextKey);

        saveKey.setBounds (796, 6, 58, 28);
        saveKey.onClick = [this] { if (onSave) onSave(); };
        addAndMakeVisible (saveKey);
        keysKey.setBounds (860, 6, 68, 28);
        keysKey.onClick = [this] { if (onToggleKeys) onToggleKeys(); };
        addAndMakeVisible (keysKey);
        settingsKey.setBounds (934, 6, 32, 28);
        settingsKey.onClick = [this] { showSettings (! sheet.isVisible()); };
        addAndMakeVisible (settingsKey);
        menuKey.setBounds (Ms50Editor::baseWidth - 40, 9, 28, 22);
        menuKey.onClick = [this] { if (onMenu) onMenu (menuKey); };
        addAndMakeVisible (menuKey);

        sheet.setTopLeftPosition (Ms50Editor::baseWidth - 12 - SettingsSheet::width, topBar + 6);
        sheet.onClose = [this] { showSettings (false); };
        addChildComponent (sheet);
        addMouseListener (this, true);   // a click on the panel closes the sheet

        keyboard.setAvailableRange (36, 96);
        keyboard.setOctaveForMiddleC (3);   // middle C is C3, as in Cubase
        keyboard.setKeyWidth ((float) Ms50Editor::baseWidth / 36.0f);
        keyboard.setScrollButtonsVisible (false);
        keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff101010));
        keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xfff4f1e8));
        keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, cn::accent.withAlpha (0.7f));
        keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, cn::accent.withAlpha (0.2f));
        keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff3a3a3a));
        keyboard.setBounds (0, interfaceBottom, Ms50Editor::baseWidth, layout::kKeysHeight);
        addChildComponent (keyboard);
        ready = true;
    }

    ~Panel() override { presets.setLookAndFeel (nullptr); }

    std::function<void()> onToggleKeys, onSave;
    std::function<void (juce::Component&)> onMenu;

    void showSettings (bool on)
    {
        sheet.setVisible (on);
        settingsKey.setLit (on);
        if (on) sheet.toFront (false);
    }
    void setKeysVisible (bool on) { keyboard.setVisible (on); keysKey.setLit (on); }

    void refreshPresets()
    {
        presets.clear (juce::dontSendNotification);
        const auto& factory = ms50::factoryPresets();
        const char* group = "";
        for (int i = 0; i < (int) factory.size(); ++i)
        {
            if (juce::String (factory[(size_t) i].group) != group) { group = factory[(size_t) i].group; presets.addSectionHeading (group); }
            presets.addItem (factory[(size_t) i].name, i + 1);
        }
        const auto mine = Ms50Processor::userPresetNames();
        if (! mine.isEmpty()) presets.addSectionHeading ("Your programs");
        for (int i = 0; i < mine.size(); ++i) presets.addItem (mine[i], firstUserPresetId + i);
        const int user = mine.indexOf (proc.currentUserPreset);
        presets.setSelectedId (user >= 0 ? firstUserPresetId + user : proc.getCurrentProgram() + 1, juce::dontSendNotification);
    }

    void tick()
    {
        if (const int serial = proc.patchSerial.load(); serial != patchSeen && dragJack < 0)
        {
            patchSeen = serial;
            patch = proc.getPatch();
            repaint();
        }
        const int l = proc.lamps.load (std::memory_order_relaxed);
        const float m = proc.meterVolts.load (std::memory_order_relaxed);
        if (l != lamps)
        {
            lamps = l;
            for (const auto& lamp : { layout::lampEg1, layout::lampEg2, layout::lampMg, layout::lampClock, layout::lampPeak, layout::lampTrig })
                repaint (circle (pt (toPanel (lamp.px, lamp.py)), 13.0f).toNearestInt());
        }
        if (std::abs (m - meter) > 0.01f) { meter = m; repaint (meterArea().expanded (2.0f).toNearestInt()); }
        if (const int count = proc.midiActivity.load (std::memory_order_relaxed); count != midiSeen) { midiSeen = count; midiGlow = 5; }
        else if (midiGlow > 0) --midiGlow;
        if ((midiGlow > 0) != midiLit) { midiLit = midiGlow > 0; repaint (970, 0, 60, topBar); }
    }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        const float wanted = std::ceil (juce::jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor()) * 4.0f) / 4.0f;
        if (background.isNull() || std::abs (wanted - backgroundScale) > 0.01f)
            renderBackground (wanted);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (background, juce::Rectangle<float> (0.0f, 0.0f, (float) Ms50Editor::baseWidth, (float) interfaceBottom));

        // LCD: the last control touched, right of the program name
        const auto text = lcdArea.withTrimmedLeft (presetBoxWidth + 20).withTrimmedRight (12);
        if (readout.isEmpty())
        {
            g.setColour (cn::lcdDim.withAlpha (0.7f));
            g.setFont (uiFont (9.5f, Face::mono, 0.12f));
            g.drawText ("PATCHABLE SYNTHESIZER", text, juce::Justification::centredRight);
        }
        else
        {
            g.setColour (cn::lcdText);
            g.setFont (uiFont (12.0f, Face::mono));
            g.drawText (readout, text, juce::Justification::centredRight);
        }
        // MIDI in
        {
            const juce::Point<float> c (990.0f, (float) topBar * 0.5f);
            if (midiLit) { g.setColour (cn::accent.withAlpha (0.3f)); g.fillEllipse (circle (c, 6.0f)); }
            g.setColour (midiLit ? cn::accent : cn::ledOff);
            g.fillEllipse (circle (c, 3.0f));
            g.setColour (cn::muted);
            g.setFont (uiFont (8.5f, Face::bold, 0.12f));
            g.drawText ("MIDI", 998, 0, 30, topBar, juce::Justification::centredLeft);
        }

        // knobs
        for (const auto& k : layout::knobs)
            drawKnob (g, pt (toPanel (k.px, k.py)), k.large ? layout::kLargeKnobRadius : layout::kSmallKnobRadius, knobAngle (knobValue[k.knob]));
        drawKnob (g, pt (toPanel (layout::kScaleKnobX, layout::kScaleKnobY)), layout::kLargeKnobRadius, scaleAngle (scalePos));

        // lamps
        const layout::LampPos lampPos[] = { layout::lampEg1, layout::lampEg2, layout::lampMg, layout::lampClock, layout::lampPeak, layout::lampTrig };
        for (int i = 0; i < 6; ++i) drawLamp (g, pt (toPanel (lampPos[i].px, lampPos[i].py)), (lamps & (1 << i)) != 0);

        drawMeterNeedle (g);
        drawButton (g);
        drawCables (g);
    }

    //==========================================================================
    // Mouse: plugs and jacks first, then the knobs, then the trigger button.
    int jackAt (juce::Point<float> p) const
    {
        int best = -1; float bestD = 17.0f;
        for (int j = 0; j < ms50::kNumJacks; ++j)
        {
            const float d = pt (layout::jackCentre (j)).getDistanceFrom (p);
            if (d < bestD) { bestD = d; best = j; }
        }
        return best;
    }
    int knobAt (juce::Point<float> p) const   // kNumKnobs = the SCALE switch
    {
        for (const auto& k : layout::knobs)
            if (pt (toPanel (k.px, k.py)).getDistanceFrom (p) <= (k.large ? layout::kLargeKnobRadius : layout::kSmallKnobRadius) + 3.0f) return k.knob;
        if (pt (toPanel (layout::kScaleKnobX, layout::kScaleKnobY)).getDistanceFrom (p) <= layout::kLargeKnobRadius + 3.0f) return ms50::kNumKnobs;
        return -1;
    }
    juce::Rectangle<float> buttonArea() const
    {
        const auto a = toPanel (layout::kButtonL, layout::kButtonT), b = toPanel (layout::kButtonR, layout::kButtonB);
        return { a.x, a.y, b.x - a.x, b.y - a.y };
    }
    juce::Rectangle<float> meterArea() const
    {
        const auto a = toPanel (layout::kMeterL, layout::kMeterT), b = toPanel (layout::kMeterR, layout::kMeterB);
        return { a.x, a.y, b.x - a.x, b.y - a.y };
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* c = e.eventComponent;
        if (sheet.isVisible() && c != &sheet && ! sheet.isParentOf (c) && c != &settingsKey)
            showSettings (false);
        if (c != this) return;
        const auto p = e.position;

        if (const int jack = jackAt (p); jack >= 0)
        {
            const int cable = patch.cableAt (jack);
            if (e.mods.isPopupMenu())
            {
                if (cable >= 0) { patch.remove (cable); commitPatch(); }
                return;
            }
            if (cable >= 0)
            {
                // pick the plug up: the other end stays where it is
                dragJack = patch.cables[cable].a == jack ? patch.cables[cable].b : patch.cables[cable].a;
                dragColour = patch.cables[cable].colour;
                dragFrom = jack;
                patch.remove (cable);
                proc.setPatch (patch, true);
                patchSeen = proc.patchSerial.load();
            }
            else
            {
                dragJack = jack; dragFrom = -1;
                dragColour = nextColour();
            }
            dragPos = p;
            repaint();
            return;
        }
        if (const int knob = knobAt (p); knob >= 0)
        {
            if (e.mods.isPopupMenu()) { knobMenu (knob); return; }
            dragKnob = knob;
            dragStart = knob == ms50::kNumKnobs ? (float) scalePos : knobValue[knob];
            lastY = p.y; lastX = p.x;
            if (knob == ms50::kNumKnobs) scaleAttachment.beginGesture(); else { knobAttachments[knob]->beginGesture(); showValue (ids::knob[knob]); }
            return;
        }
        if (buttonArea().contains (p)) { buttonHeld = true; trigAttachment.setValueAsCompleteGesture (1.0f); }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != this) return;
        if (dragJack >= 0) { dragPos = e.position; hoverJack = jackAt (e.position); repaint(); return; }
        if (dragKnob < 0) return;
        const float delta = (lastY - e.position.y) + (e.position.x - lastX);
        lastY = e.position.y; lastX = e.position.x;
        if (dragKnob == ms50::kNumKnobs)
        {
            dragStart = juce::jlimit (0.0f, 3.0f, dragStart + delta / 22.0f);
            scaleAttachment.setValueAsPartOfGesture ((float) juce::roundToInt (dragStart));
        }
        else
        {
            dragStart = juce::jlimit (0.0f, 1.0f, dragStart + delta / (e.mods.isShiftDown() ? 1600.0f : 200.0f));
            knobAttachments[dragKnob]->setValueAsPartOfGesture (dragStart);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != this) return;
        if (dragJack >= 0)
        {
            const int target = jackAt (e.position);
            // a plug dropped on a free jack makes the cable; dropped anywhere else it is taken away
            if (target >= 0 && target != dragJack && ! patch.plugged (target))
            {
                patch.add (dragJack, target, dragColour);
                readout = jackName (dragJack) + "  >  " + jackName (target);
            }
            else if (target == dragJack && dragFrom < 0) {}   // a click on an empty jack
            dragJack = -1; hoverJack = -1;
            commitPatch (dragFrom < 0);
            dragFrom = -1;
            return;
        }
        if (dragKnob >= 0)
        {
            if (dragKnob == ms50::kNumKnobs) scaleAttachment.endGesture(); else knobAttachments[dragKnob]->endGesture();
            dragKnob = -1;
        }
        if (buttonHeld) { buttonHeld = false; trigAttachment.setValueAsCompleteGesture (0.0f); }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != this) return;
        if (jackAt (e.position) >= 0) return;
        const int knob = knobAt (e.position);
        if (knob >= 0 && knob < ms50::kNumKnobs)
            if (auto* param = proc.apvts.getParameter (ids::knob[knob]))
                knobAttachments[knob]->setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue()));
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (e.eventComponent != this) return;
        const int knob = knobAt (e.position);
        if (knob >= 0 && knob < ms50::kNumKnobs)
            knobAttachments[knob]->setValueAsCompleteGesture (juce::jlimit (0.0f, 1.0f, knobValue[knob] + wheel.deltaY * (e.mods.isShiftDown() ? 0.02f : 0.12f)));
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != this) return;
        const int jack = jackAt (e.position);
        if (jack != hoverJack)
        {
            hoverJack = jack;
            if (jack >= 0) { readout = jackName (jack); repaint (lcdArea); }
        }
        setMouseCursor (jack >= 0 || buttonArea().contains (e.position) ? juce::MouseCursor::PointingHandCursor
                        : knobAt (e.position) >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    }

private:
    void commitPatch (bool undoable = true)
    {
        proc.setPatch (patch, undoable);
        patchSeen = proc.patchSerial.load();
        repaint();
    }

    int nextColour() const
    {
        int used[5] = { 0, 0, 0, 0, 0 };
        for (int i = 0; i < patch.count; ++i) ++used[patch.cables[i].colour % 5];
        int best = 0;
        for (int i = 1; i < 5; ++i) if (used[i] < used[best]) best = i;
        return best;
    }

    void knobMenu (int knob)
    {
        if (knob >= ms50::kNumKnobs) return;
        juce::PopupMenu menu;
        menu.setLookAndFeel (&menuLook);
        juce::Component::SafePointer<Panel> safe (this);
        menu.addItem ("Type a value...", [safe, knob]
        {
            if (safe == nullptr) return;
            auto* param = safe->proc.apvts.getParameter (ids::knob[knob]);
            auto* box = new juce::AlertWindow (param->getName (64), "The number on the panel, 0 to 10:", juce::MessageBoxIconType::NoIcon, safe.getComponent());
            box->setLookAndFeel (&safe->menuLook);
            const bool bipolar = knob == ms50::kVcoPitch || knob == ms50::kVsVolts;
            if (bipolar) box->setMessage ("The number on the panel, -5 to +5:");
            box->addTextEditor ("value", juce::String ((safe->knobValue[knob] - (bipolar ? 0.5f : 0.0f)) * 10.0f, 2));
            box->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            box->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            box->enterModalState (true, juce::ModalCallbackFunction::create ([safe, box, knob, bipolar] (int result)
            {
                if (result == 1 && safe != nullptr)
                    safe->knobAttachments[knob]->setValueAsCompleteGesture (juce::jlimit (0.0f, 1.0f,
                        (float) box->getTextEditorContents ("value").replaceCharacter (',', '.').getDoubleValue() / 10.0f + (bipolar ? 0.5f : 0.0f)));
            }), true);
        });
        menu.addItem ("Reset", [safe, knob]
        {
            if (safe == nullptr) return;
            auto* param = safe->proc.apvts.getParameter (ids::knob[knob]);
            safe->knobAttachments[knob]->setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue()));
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
    }

    void stepPreset (int delta)
    {
        const int n = presets.getNumItems();
        if (n > 0) presets.setSelectedItemIndex ((presets.getSelectedItemIndex() + delta + n) % n);
    }

    void showValue (const char* id)
    {
        if (auto* param = proc.apvts.getParameter (id))
            readout = param->getName (64).toUpperCase() + ": " + param->getCurrentValueAsText();
    }

    //==========================================================================
    void drawMeterNeedle (juce::Graphics& g) const
    {
        // The scale is a shallow arc: its centre lies far below the face (measured: +/-6 V is +/-15.3 degrees).
        const auto face = meterArea();
        const float radius = 168.0f, zeroY = face.getY() + face.getHeight() * 0.50f;
        const juce::Point<float> pivot (face.getCentreX(), zeroY + radius);
        const float a = juce::jlimit (-7.4f, 7.4f, meter) / 6.0f * 15.3f * kPi / 180.0f;
        g.saveState();
        g.reduceClipRegion (face.reduced (2.0f).toNearestInt());
        const juce::Point<float> dir (std::sin (a), -std::cos (a));
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawLine ({ pivot + dir * (radius - 62.0f) + juce::Point<float> (1.5f, 1.0f), pivot + dir * (radius + 22.0f) + juce::Point<float> (1.5f, 1.0f) }, 1.4f);
        g.setColour (juce::Colour (0xff141414));
        g.drawLine ({ pivot + dir * (radius - 62.0f), pivot + dir * (radius + 22.0f) }, 1.3f);
        g.restoreState();
    }

    void drawButton (juce::Graphics& g) const
    {
        // a cream key cap standing out of a black well; it has yellowed, more at the edges
        auto r = buttonArea();
        g.setColour (juce::Colour (0xff040404));
        g.fillRoundedRectangle (r.expanded (3.0f), 2.5f);
        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.drawRoundedRectangle (r.expanded (3.0f).translated (0.0f, 0.7f), 2.5f, 0.7f);
        if (! trigDown) softShadow (g, r.expanded (5.0f).translated (2.0f, 6.0f), 0.7f);
        if (trigDown) r = r.reduced (1.4f).translated (0.0f, 1.2f);
        // the cap's sloping sides, then its flat top
        g.setGradientFill (juce::ColourGradient (buttonIvory.darker (0.05f), r.getX(), r.getY(), buttonIvory.darker (0.55f), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 2.2f);
        const auto topFace = r.reduced (3.2f).translated (-0.6f, -1.0f);
        juce::ColourGradient cap (buttonIvory.brighter (trigDown ? 0.05f : 0.35f), topFace.getX(), topFace.getY(), buttonIvory.darker (trigDown ? 0.22f : 0.10f), topFace.getRight(), topFace.getBottom(), false);
        g.setGradientFill (cap);
        g.fillRoundedRectangle (topFace, 1.6f);
        {
            juce::ColourGradient aged (juce::Colours::transparentBlack, topFace.getCentreX(), topFace.getCentreY(), juce::Colour (0xff9a7a2c).withAlpha (0.22f), topFace.getRight() + 6.0f, topFace.getCentreY(), true);
            g.setGradientFill (aged);
            g.fillRoundedRectangle (topFace, 1.6f);
        }
        g.setColour (juce::Colours::white.withAlpha (trigDown ? 0.12f : 0.55f));
        g.drawLine (topFace.getX() + 1.5f, topFace.getY() + 0.8f, topFace.getRight() - 1.5f, topFace.getY() + 0.8f, 0.9f);
        g.drawLine (topFace.getX() + 0.8f, topFace.getY() + 1.5f, topFace.getX() + 0.8f, topFace.getBottom() - 1.5f, 0.7f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 2.2f, 0.8f);
    }

    static void drawPlug (juce::Graphics& g, juce::Point<float> c, juce::Colour colour)
    {
        // a moulded plug seen end on: the ribbed grip as rings, the strain relief in the middle
        softShadow (g, circle (c, 19.0f).translated (3.0f, 7.0f), 0.5f);
        softShadow (g, circle (c, 14.0f).translated (0.5f, 1.5f), 0.8f);
        juce::ColourGradient body (colour.brighter (0.45f), c.x - 5.0f, c.y - 7.0f, colour.darker (0.65f), c.x + 9.0f, c.y + 11.0f, true);
        body.addColour (0.5, colour);
        g.setGradientFill (body);
        g.fillEllipse (circle (c, 11.5f));
        for (float rr : { 10.0f, 8.4f, 6.8f })
        {
            g.setColour (juce::Colours::black.withAlpha (0.22f));
            g.drawEllipse (circle (c, rr), 0.9f);
            juce::Path lit; lit.addCentredArc (c.x, c.y, rr - 0.8f, rr - 0.8f, 0.0f, -2.2f, -0.3f, true);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.strokePath (lit, juce::PathStrokeType (0.7f));
        }
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (circle (c, 11.5f), 0.8f);
        g.setGradientFill (juce::ColourGradient (colour.darker (0.15f), c.x - 2.0f, c.y - 3.0f, colour.darker (0.6f), c.x + 4.0f, c.y + 5.0f, true));
        g.fillEllipse (circle (c, 5.2f));
        g.setColour (juce::Colours::white.withAlpha (0.30f));
        g.fillEllipse (c.x - 6.5f, c.y - 8.0f, 4.5f, 2.6f);
    }

    static void drawCable (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, juce::Colour colour, bool endPlug)
    {
        const float dist = a.getDistanceFrom (b);
        const float sag = 26.0f + dist * 0.22f, floor = (float) interfaceBottom - 6.0f;   // a cable does not hang out of the window
        juce::Path path;
        path.startNewSubPath (a);
        path.cubicTo (a.x + (b.x - a.x) * 0.2f, juce::jmin (floor + 14.0f, a.y + sag), a.x + (b.x - a.x) * 0.8f, juce::jmin (floor + 14.0f, b.y + sag), b.x, b.y);
        // the cable hangs in front of the panel: a wide soft shadow well below it, a tighter one near
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        g.strokePath (path, juce::PathStrokeType (13.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (5.0f, 11.0f));
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        g.strokePath (path, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (4.0f, 8.5f));
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.strokePath (path, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (3.0f, 6.0f));
        g.setColour (colour.darker (0.45f));
        g.strokePath (path, juce::PathStrokeType (5.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (3.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (colour.brighter (0.7f).withAlpha (0.6f));
        g.strokePath (path, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (-0.7f, -1.0f));
        drawPlug (g, a, colour);
        if (endPlug) drawPlug (g, b, colour);
    }

    void drawCables (juce::Graphics& g) const
    {
        for (int i = 0; i < patch.count; ++i)
            drawCable (g, pt (layout::jackCentre (patch.cables[i].a)), pt (layout::jackCentre (patch.cables[i].b)), cableColours[patch.cables[i].colour % 5], true);
        if (dragJack >= 0)
        {
            const bool lands = hoverJack >= 0 && hoverJack != dragJack && ! patch.plugged (hoverJack);
            drawCable (g, pt (layout::jackCentre (dragJack)), lands ? pt (layout::jackCentre (hoverJack)) : dragPos, cableColours[dragColour % 5], true);
        }
    }

    //==========================================================================
    void renderBackground (float scale)
    {
        backgroundScale = scale;
        const int w = Ms50Editor::baseWidth, h = interfaceBottom;
        background = juce::Image (juce::Image::RGB, juce::roundToInt ((float) w * scale), juce::roundToInt ((float) h * scale), false);
        juce::Graphics g (background);
        g.addTransform (juce::AffineTransform::scale (scale));

        // ---- the face: grey-black paint on steel, lit from above
        g.fillAll (panelFace);
        const juce::Rectangle<float> faceArea (0.0f, (float) topBar, (float) w, (float) layout::kFaceHeight);
        const juce::Rectangle<float> stripArea (0.0f, (float) faceBottom, (float) w, (float) layout::kJunctionHeight);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.075f), 0.0f, (float) topBar, juce::Colours::black.withAlpha (0.20f), 0.0f, (float) faceBottom, false));
        g.fillRect (faceArea);
        {
            // a broad, soft reflection of the room: brighter towards the upper right
            juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.085f), (float) w * 0.78f, (float) topBar + 60.0f, juce::Colours::transparentWhite, (float) w * 0.78f - 620.0f, (float) topBar + 60.0f, true);
            g.setGradientFill (sheen);
            g.fillRect (faceArea);
        }
        // ---- the sloping strip with the junctions catches more light
        g.setGradientFill (juce::ColourGradient (stripTop, 0.0f, (float) faceBottom, stripBottom, 0.0f, (float) junctionBottom, false));
        g.fillRect (stripArea);

        // ---- the paint itself: cloudy, slightly uneven, with a fine grain
        const juce::Rectangle<float> metal (0.0f, (float) topBar, (float) w, (float) (junctionBottom - topBar));
        mottle (g, metal, 101, 0.075f, 46.0f);
        mottle (g, metal, 202, 0.055f, 15.0f);
        g.saveState();
        g.addTransform (juce::AffineTransform::scale (0.5f));
        g.setTiledImageFill (fineGrain(), 0, 0, 1.0f);
        g.fillRect (0, topBar * 2, w * 2, (junctionBottom - topBar) * 2);
        g.restoreState();

        // ---- forty years of use
        {
            juce::Random rng (1978);
            // where fingers have polished the paint around the controls
            for (const auto& k : layout::knobs)
            {
                const auto c = pt (toPanel (k.px, k.py));
                const float r = (k.large ? layout::kLargeKnobRadius : layout::kSmallKnobRadius) * (2.0f + rng.nextFloat() * 0.5f);
                juce::ColourGradient worn (juce::Colours::white.withAlpha (0.030f + 0.020f * rng.nextFloat()), c.x, c.y, juce::Colours::transparentWhite, c.x + r, c.y, true);
                g.setGradientFill (worn);
                g.fillEllipse (circle (c, r));
            }
            // dull smudges
            for (int i = 0; i < 26; ++i)
            {
                const juce::Point<float> c (rng.nextFloat() * (float) w, (float) topBar + rng.nextFloat() * (float) (junctionBottom - topBar));
                const float rx = 18.0f + rng.nextFloat() * 60.0f, ry = 8.0f + rng.nextFloat() * 22.0f;
                const bool dark = rng.nextFloat() < 0.4f;
                juce::ColourGradient smudge ((dark ? juce::Colours::black : juce::Colours::white).withAlpha (0.022f + 0.03f * rng.nextFloat()), c.x, c.y,
                                             juce::Colours::transparentBlack.withAlpha (0.0f), c.x + rx, c.y, true);
                g.saveState();
                g.addTransform (juce::AffineTransform::rotation (rng.nextFloat() * 3.0f, c.x, c.y).scaled (1.0f, ry / rx, c.x, c.y));
                g.setGradientFill (smudge);
                g.fillEllipse (circle (c, rx));
                g.restoreState();
            }
            // hairline scratches, mostly along the way a sleeve or a cable drags
            for (int i = 0; i < 70; ++i)
            {
                const juce::Point<float> a (rng.nextFloat() * (float) w, (float) topBar + rng.nextFloat() * (float) (junctionBottom - topBar));
                const float len = 6.0f + rng.nextFloat() * rng.nextFloat() * 70.0f, ang = (rng.nextFloat() - 0.5f) * (rng.nextFloat() < 0.75f ? 0.7f : 3.0f);
                juce::Path scratch;
                scratch.startNewSubPath (a);
                scratch.quadraticTo (a.x + len * 0.5f * std::cos (ang) + (rng.nextFloat() - 0.5f) * 3.0f, a.y + len * 0.5f * std::sin (ang) + (rng.nextFloat() - 0.5f) * 3.0f,
                                     a.x + len * std::cos (ang), a.y + len * std::sin (ang));
                g.setColour (juce::Colours::white.withAlpha (0.035f + 0.07f * rng.nextFloat()));
                g.strokePath (scratch, juce::PathStrokeType (0.35f + 0.4f * rng.nextFloat()));
            }
            // chips: the paint gone down to the primer, a few in a cluster as on the unit in the photos
            auto chip = [&g, &rng] (juce::Point<float> c, float size)
            {
                juce::Path p;
                const int n = 5 + rng.nextInt (4);
                for (int i = 0; i < n; ++i)
                {
                    const float a = (float) i / (float) n * 6.2832f, rr = size * (0.5f + rng.nextFloat() * 0.6f);
                    const juce::Point<float> q (c.x + rr * std::cos (a), c.y + rr * 0.7f * std::sin (a));
                    if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
                }
                p.closeSubPath();
                g.setColour (juce::Colour (0xff0e0f10).withAlpha (0.85f));
                g.fillPath (p);
                g.setColour (juce::Colours::white.withAlpha (0.16f));
                g.strokePath (p, juce::PathStrokeType (0.4f), juce::AffineTransform::translation (0.3f, 0.5f));
            };
            const auto cluster = pt (toPanel (1540.0f, 505.0f));
            for (int i = 0; i < 5; ++i) chip (cluster + juce::Point<float> ((float) i * 4.5f + rng.nextFloat() * 3.0f, rng.nextFloat() * 5.0f), 0.9f + rng.nextFloat() * 1.3f);
            for (int i = 0; i < 16; ++i)
                chip ({ rng.nextFloat() * (float) w, (float) topBar + 8.0f + rng.nextFloat() * (float) (junctionBottom - topBar - 16) }, 0.5f + rng.nextFloat() * 1.1f);
            // dust in the corners and along the bottom edge
            for (int i = 0; i < 420; ++i)
            {
                const float y = (float) topBar + (float) (junctionBottom - topBar) * std::pow (rng.nextFloat(), 0.6f);
                g.setColour (juce::Colour (0xffd8d2c4).withAlpha (0.05f + 0.16f * rng.nextFloat() * rng.nextFloat()));
                const float s = 0.4f + rng.nextFloat() * 0.8f;
                g.fillEllipse (rng.nextFloat() * (float) w, y, s, s);
            }
        }

        // ---- the fold between face and strip, the top lip, the edges under the side cheeks
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0.0f, (float) faceBottom - 5.0f, juce::Colours::transparentBlack, 0.0f, (float) faceBottom - 14.0f, false));
        g.fillRect (0.0f, (float) faceBottom - 14.0f, (float) w, 14.0f);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.fillRect (0.0f, (float) faceBottom - 0.8f, (float) w, 1.4f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), 0.0f, (float) faceBottom + 0.6f, juce::Colours::transparentWhite, 0.0f, (float) faceBottom + 5.0f, false));
        g.fillRect (0.0f, (float) faceBottom + 0.6f, (float) w, 5.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.6f), 0.0f, (float) junctionBottom, juce::Colours::transparentBlack, 0.0f, (float) junctionBottom - 12.0f, false));
        g.fillRect (0.0f, (float) junctionBottom - 12.0f, (float) w, 12.0f);
        for (int side = 0; side < 2; ++side)
        {
            const float x0 = side == 0 ? 0.0f : (float) w, x1 = side == 0 ? 16.0f : (float) w - 16.0f;
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.62f), x0, 0.0f, juce::Colours::transparentBlack, x1, 0.0f, false));
            g.fillRect (side == 0 ? 0 : w - 16, topBar, 16, junctionBottom - topBar);
        }
        // ---- keyboard interface: Contenu's own strip, not part of the unit
        g.setGradientFill (juce::ColourGradient (cn::background, 0.0f, (float) junctionBottom, juce::Colour (0xff1b1c1e), 0.0f, (float) h, false));
        g.fillRect (0, junctionBottom, w, layout::kInterfaceHeight);
        g.setColour (cn::keyBorder);
        g.fillRect (0, junctionBottom, w, 1);

        // ---- top bar (Contenu)
        g.setGradientFill (juce::ColourGradient (cn::panel, 0.0f, 0.0f, cn::background, 0.0f, (float) topBar, false));
        g.fillRect (0, 0, w, topBar);
        g.setColour (cn::keyBorder);
        g.fillRect (0, topBar - 1, w, 1);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0.0f, (float) topBar, juce::Colours::transparentBlack, 0.0f, (float) topBar + 7.0f, false));
        g.fillRect (0, topBar, w, 7);
        contenu::brand::drawBadge (g, { 14, 0, 136, topBar }, ms50Product(), cn::text, 13.5f);
        {
            const auto lcd = lcdArea.toFloat();
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRoundedRectangle (lcd.translated (0.0f, 1.0f), 7.0f);
            g.setColour (cn::lcdBg);
            g.fillRoundedRectangle (lcd, 7.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.45f), 0.0f, lcd.getY(), juce::Colours::transparentBlack, 0.0f, lcd.getY() + 6.0f, false));
            g.fillRoundedRectangle (lcd, 7.0f);
            g.setColour (cn::keyBorder);
            g.drawRoundedRectangle (lcd, 7.0f, 1.0f);
        }
        {
            // the maker, quiet, next to the menu
            const auto quiet = cn::text.withAlpha (0.38f);
            const float right = (float) (w - 12 - 28 - 10);
            contenu::brand::drawMark (g, { right - 76.0f, 11.0f, 18.0f, 18.0f }, quiet, quiet);
            g.setColour (quiet);
            g.setFont (uiFont (13.0f, Face::display, 0.02f));
            g.drawText ("contenu", juce::Rectangle<float> (right - 55.0f, 0.0f, 58.0f, (float) topBar - 1.0f), juce::Justification::centredLeft);
        }

        drawFaceLegends (g);
        drawJunctionStrip (g);
        drawInterfaceStrip (g);
    }

    static float X (float px, float py = 800.0f) { return toPanel (px, py).x; }
    static float Y (float py) { return toPanel (900.0f, py).y; }

    static void title (juce::Graphics& g, const char* line1, const char* line2, float px, float py = 365.0f, bool centred = false)
    {
        const auto p = toPanel (px, py);
        const auto just = centred ? juce::Justification::centred : juce::Justification::left;
        legendText (g, line1, p.x, p.y, 9.5f, just);
        if (line2 != nullptr) legendText (g, line2, p.x, p.y + 9.4f, 9.5f, just);
    }

    void drawFaceLegends (juce::Graphics& g) const
    {
        using namespace layout;
        g.setColour (legend);
        // ---- module rules
        const float top = Y (356.0f), bottom = Y (828.0f), mid = Y (548.0f);
        for (float x : { 380.0f, 483.0f, 585.8f, 682.5f, 779.1f, 925.2f, 1022.4f, 1226.3f })
            g.fillRect (X (x) - 0.8f, top, 1.6f, bottom - top);
        for (float x : { 1126.2f, 1469.2f }) g.fillRect (X (x) - 0.8f, top, 1.6f, mid - 6.0f - top);
        g.fillRect (X (1126.5f) - 0.8f, Y (640.0f), 1.6f, bottom - Y (640.0f));
        for (float x : { 1325.6f, 1422.0f, 1517.3f }) g.fillRect (X (x) - 0.8f, mid + 4.0f, 1.6f, bottom - mid - 4.0f);
        g.fillRect (X (1029.0f), mid - 0.8f, X (1220.0f) - X (1029.0f), 1.6f);
        g.fillRect (X (1233.0f), mid - 0.8f, X (1616.0f) - X (1233.0f), 1.6f);
        g.fillRect (X (1029.0f), Y (640.0f) - 0.8f, X (1220.0f) - X (1029.0f), 1.6f);
        g.fillRect (X (1332.0f), Y (678.5f) - 0.6f, X (1415.0f) - X (1332.0f), 1.2f);

        // ---- module names
        title (g, "VOLTAGE CONTROLLED", "OSCILLATOR", 243.0f);
        title (g, "VOLTAGE CONTROLLED", "LOWPASS FILTER", 389.0f);
        title (g, "VOLTAGE CONTROLLED", "AMPLIFIER", 491.0f);
        title (g, "ENVELOPE", "GENERATOR 1", 604.0f);
        title (g, "ENVELOPE", "GENERATOR 2", 700.0f);
        title (g, "MODULATION GENERATOR", nullptr, 791.0f);
        title (g, "ADDING AMPLIFIER", nullptr, 930.0f);
        title (g, "VOLTAGE SUPPLY", nullptr, 1031.0f);
        title (g, "INTEGRATOR", nullptr, 1172.5f, 365.0f, true);
        title (g, "VOLTMETER", nullptr, 1360.0f, 365.0f, true);
        title (g, "TRIG SWITCH", nullptr, 1545.0f, 365.0f, true);
        title (g, "INVERTER", nullptr, 1125.0f, 557.0f, true);
        title (g, "SAMPLE & HOLD", nullptr, 1236.0f, 557.0f);
        title (g, "NOISE", "GENERATOR", 1343.0f, 557.0f);
        title (g, "AUDIO", "AMPLIFIER", 1443.0f, 557.0f);
        title (g, "HEADPHONE", "AMPLIFIER", 1531.0f, 557.0f);
        title (g, "VOLTAGE CONTROLLED", "AMPLIFIER", 1030.0f, 651.0f);
        title (g, "RING", "MODULATOR", 1147.0f, 651.0f);
        title (g, "DIVIDER", nullptr, 1373.0f, 689.0f, true);

        // ---- knob scales and names
        static const char* const knobLabel[ms50::kNumKnobs] = {
            "PITCH", "PW/PWM", "FREQ MODULATION A", "FREQ MODULATION B", "CUTOFF FREQUENCY", "PEAK", nullptr, "LOW-CUT FILTER", "INTENSITY",
            "ATTACK TIME", "DECAY TIME", "SUSTAIN LEVEL", "RELEASE TIME", "HOLD TIME", "DELAY TIME", "ATTACK TIME", "RELEASE TIME",
            "FREQUENCY", "PW/PWM", "FREQ MODULATION", "CH-1 LEVEL", "CH-2 LEVEL", "CH-3 LEVEL", nullptr, nullptr, "CLOCK", "LEVEL", "LEVEL" };
        for (const auto& k : knobs)
        {
            const auto c = pt (toPanel (k.px, k.py));
            const float r = k.large ? kLargeKnobRadius : kSmallKnobRadius;
            const float t0 = k.large ? r * 1.05f : r * 1.10f, t1 = k.large ? r * 1.24f : r * 1.25f, tn = k.large ? r * 1.40f : r * 1.40f;
            g.setColour (legend);
            for (int i = 0; i <= 10; ++i)
            {
                const float a = knobAngle ((float) i / 10.0f);
                const juce::Point<float> dir (std::sin (a), -std::cos (a));
                g.drawLine ({ c + dir * t0, c + dir * t1 }, 1.15f);
                if (k.style == plain) continue;
                const auto n = c + dir * tn;
                const juce::String text = k.style == bipolar ? (i == 5 ? juce::String ("0") : (i < 5 ? "-" : "+") + juce::String (std::abs (i - 5))) : juce::String (i);
                g.setFont (legendFont (k.large ? 7.6f : 6.8f));
                g.drawText (text, juce::Rectangle<float> (20.0f, 10.0f).withCentre (n), juce::Justification::centred, false);
            }
            if (knobLabel[k.knob] != nullptr)
                legendText (g, knobLabel[k.knob], c.x, c.y + (k.large ? 41.0f : 30.5f), 8.0f);
        }
        {
            const auto c = pt (toPanel (430.0f, 640.0f));
            legendText (g, "CUTOFF FREQUENCY", c.x - 30.0f, c.y + 30.5f, 8.0f, juce::Justification::left);
            legendText (g, "MODULATION", c.x - 30.0f, c.y + 38.5f, 8.0f, juce::Justification::left);
        }
        // pulse width: a square at one end, a sliver at the other
        for (const auto& k : { knobs[ms50::kVcoPw], knobs[ms50::kMgPw] })
        {
            const auto c = pt (toPanel (k.px, k.py));
            const bool mg = k.knob == ms50::kMgPw;
            auto shape = [&g] (float x, float y, float high, float width)
            {
                juce::Path p;
                p.startNewSubPath (x - width, y + 3.0f); p.lineTo (x - width * high, y + 3.0f); p.lineTo (x - width * high, y - 3.0f);
                p.lineTo (x + width * high, y - 3.0f); p.lineTo (x + width * high, y + 3.0f); p.lineTo (x + width, y + 3.0f);
                g.strokePath (p, juce::PathStrokeType (1.1f));
            };
            g.setColour (legend);
            if (mg) { shape (c.x - 36.0f, c.y + 4.0f, 0.7f, 7.0f); shape (c.x + 36.0f, c.y + 4.0f, 0.22f, 7.0f); shape (c.x, c.y - 31.0f, 0.5f, 6.0f); }
            else    { shape (c.x + 3.0f, c.y - 31.0f, 0.5f, 6.0f); shape (c.x + 31.0f, c.y + 19.0f, 0.15f, 8.0f); }
        }
        // SCALE: four positions
        {
            const auto c = pt (toPanel (kScaleKnobX, kScaleKnobY));
            static const char* const feet[] = { "32'", "16'", "8'", "4'" };
            for (int i = 0; i < 4; ++i)
            {
                const float a = scaleAngle (i);
                const juce::Point<float> dir (std::sin (a), -std::cos (a));
                g.setColour (legend);
                g.drawLine ({ c + dir * (kLargeKnobRadius * 1.05f), c + dir * (kLargeKnobRadius * 1.24f) }, 1.15f);
                g.setFont (legendFont (8.4f));
                g.drawText (feet[i], juce::Rectangle<float> (24.0f, 10.0f).withCentre (c + dir * (kLargeKnobRadius * 1.48f)), juce::Justification::centred, false);
            }
            legendText (g, "SCALE", c.x, c.y + 44.0f, 8.2f);
        }

        // ---- amplifier symbols
        auto amp = [&g] (juce::Point<float> c, const char* text, bool control, bool twoInputs)
        {
            juce::Path tri;
            tri.addTriangle (c.x - 17.0f, c.y - 15.0f, c.x - 17.0f, c.y + 15.0f, c.x + 17.0f, c.y);
            g.setColour (legend);
            g.strokePath (tri, juce::PathStrokeType (1.2f));
            if (twoInputs)
            {
                g.fillRect (c.x - 30.0f, c.y - 7.5f, 13.0f, 1.2f); g.fillRect (c.x - 30.0f, c.y + 6.5f, 13.0f, 1.2f);
                legendText (g, "A", c.x - 36.0f, c.y - 7.0f, 7.0f); legendText (g, "B", c.x - 36.0f, c.y + 7.0f, 7.0f);
            }
            else g.fillRect (c.x - 32.0f, c.y - 0.6f, 15.0f, 1.2f);
            g.setColour (legend);
            g.fillRect (c.x + 17.0f, c.y - 0.6f, 14.0f, 1.2f);
            if (control)
            {
                g.fillRect (c.x - 2.6f, c.y + 8.0f, 1.2f, 13.0f);
                juce::Path head; head.addTriangle (c.x - 5.0f, c.y + 12.5f, c.x + 1.0f, c.y + 12.5f, c.x - 2.0f, c.y + 7.5f);
                g.fillPath (head);
            }
            if (juce::String (text) == "AxB") legendText (g, juce::String::fromUTF8 ("A\xc3\x97" "B"), c.x - 6.0f, c.y, 8.6f);
            else legendText (g, text, c.x - 6.0f, c.y, 8.6f);
        };
        amp (pt (toPanel (535.0f, 467.0f)), "VCA", true, false);
        amp (pt (toPanel (1072.5f, 692.5f)), "VCA", true, false);
        amp (pt (toPanel (1175.0f, 691.0f)), "AxB", false, true);
        {
            const auto c = pt (toPanel (1127.0f, 600.0f));
            amp (c, "-1", false, false);
            g.setColour (legend);
            g.fillRect (X (1087.0f, 600.0f), c.y - 0.6f, c.x - 32.0f - X (1087.0f, 600.0f), 1.2f);
            g.fillRect (c.x + 31.0f, c.y - 0.6f, X (1165.0f, 600.0f) - c.x - 31.0f, 1.2f);
        }

        // ---- jacks with their legends
        int seed = 0;
        for (const auto& j : jacks)
        {
            const auto c = pt (toPanel (j.px, j.py));
            const bool noise = j.glyph == pinkWave || j.glyph == whiteWave;
            if (j.label != nullptr) legendText (g, juce::String::fromUTF8 (j.label), c.x, c.y - (noise ? 33.0f : 21.5f), 7.9f);
            if (j.glyph != none) drawGlyph (g, j.glyph, c.x - (j.glyph == env1 || j.glyph == env2 || j.glyph == env3 ? 2.0f : 0.0f), c.y - (noise ? 24.0f : 21.5f));
            if (j.range != nullptr) legendText (g, j.range, c.x, c.y + 23.5f, 6.9f);
            if (j.rangeGlyph != none) drawGlyph (g, j.rangeGlyph, c.x + 2.0f, c.y + 23.5f);
            drawJack (g, c, ++seed);
        }
        {
            const auto c = pt (toPanel (kHpOutX, kRowB));
            legendText (g, "OUT", c.x, c.y - 21.5f, 7.9f);
            drawJack (g, c, ++seed);
        }
        legendText (g, "PEAK", X (1468.0f, 597.0f), Y (576.0f), 7.2f);

        // ---- trimmer hole plugs and the panel screws
        for (const auto& p : { layout::Point { 237.5f, 436.5f }, { 347.5f, 496.5f }, { 398.0f, 545.0f }, { 397.0f, 625.0f }, { 502.5f, 498.5f }, { 804.0f, 498.5f }, { 937.5f, 495.0f } })
            drawHolePlug (g, pt (toPanel (p.x, p.y)));
        int screw = 0;
        for (const auto& p : { layout::Point { 189.0f, 409.0f }, { 181.0f, 782.0f }, { 1610.0f, 407.5f }, { 1620.0f, 776.0f } })
            drawScrew (g, pt (toPanel (p.x, p.y)), ++screw);
        for (float x : { 260.0f, 685.0f, 1118.0f, 1545.0f })
            drawScrew (g, { X (x), (float) junctionBottom - 11.0f }, ++screw);

        // ---- voltmeter face
        {
            const auto face = meterArea();
            // the window is cut into the panel: a dark reveal, then the lamp-lit scale card behind glass
            softShadow (g, face.expanded (9.0f, 7.0f).translated (0.0f, 3.0f), 0.35f);
            g.setColour (juce::Colour (0xff050505));
            g.fillRoundedRectangle (face.expanded (3.2f), 2.0f);
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.drawRoundedRectangle (face.expanded (3.2f).translated (0.0f, 0.7f), 2.0f, 0.7f);
            g.setGradientFill (juce::ColourGradient (meterTop.darker (0.10f), 0.0f, face.getY(), meterBottom.darker (0.18f), 0.0f, face.getBottom(), false));
            g.fillRect (face);
            {
                // the bulb sits below the card: a warm bloom from the bottom centre
                juce::ColourGradient bulb (juce::Colour (0xfffff3c0).withAlpha (0.95f), face.getCentreX(), face.getBottom() + 4.0f,
                                           juce::Colours::transparentWhite, face.getCentreX() + face.getWidth() * 0.62f, face.getBottom() + 4.0f, true);
                bulb.addColour (0.35, juce::Colour (0xffffe58a).withAlpha (0.45f));
                g.saveState();
                g.reduceClipRegion (face.toNearestInt());
                g.setGradientFill (bulb);
                g.fillRect (face);
                juce::ColourGradient amber (juce::Colour (0xffe8962a).withAlpha (0.20f), face.getCentreX(), face.getBottom(), juce::Colours::transparentBlack, face.getCentreX() + face.getWidth() * 0.35f, face.getBottom(), true);
                g.setGradientFill (amber);
                g.fillRect (face);
                g.restoreState();
            }
            const float radius = 168.0f, zeroY = face.getY() + face.getHeight() * 0.50f;
            const juce::Point<float> pivot (face.getCentreX(), zeroY + radius);
            const juce::Colour ink (0xff2a2418), red (0xffc8372a);
            auto angleFor = [] (float volts) { return volts / 6.0f * 15.3f * kPi / 180.0f; };
            juce::Path arc;
            arc.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, angleFor (-6.6f), angleFor (6.6f), true);
            g.setColour (ink);
            g.strokePath (arc, juce::PathStrokeType (1.0f));
            juce::Path redArc;
            redArc.addCentredArc (pivot.x, pivot.y, radius - 3.5f, radius - 3.5f, 0.0f, angleFor (0.0f), angleFor (6.0f), true);
            g.setColour (red);
            g.strokePath (redArc, juce::PathStrokeType (1.6f));
            for (int v = -6; v <= 6; ++v)
            {
                const float a = angleFor ((float) v);
                const juce::Point<float> dir (std::sin (a), -std::cos (a));
                g.setColour (ink);
                g.drawLine ({ pivot + dir * radius, pivot + dir * (radius + ((v % 2) == 0 ? 6.0f : 3.5f)) }, (v % 2) == 0 ? 1.1f : 0.8f);
                if ((v % 2) == 0)
                {
                    g.setFont (uiFont (8.6f, Face::sans));
                    g.drawText (juce::String (std::abs (v)), juce::Rectangle<float> (14.0f, 10.0f).withCentre (pivot + dir * (radius + 12.5f)), juce::Justification::centred, false);
                }
            }
            g.setFont (uiFont (9.5f, Face::sans));
            g.drawText ("-", juce::Rectangle<float> (10.0f, 10.0f).withCentre (pivot + juce::Point<float> (std::sin (angleFor (-7.1f)), -std::cos (angleFor (-7.1f))) * (radius + 12.0f)), juce::Justification::centred, false);
            g.drawText ("+", juce::Rectangle<float> (10.0f, 10.0f).withCentre (pivot + juce::Point<float> (std::sin (angleFor (7.1f)), -std::cos (angleFor (7.1f))) * (radius + 12.0f)), juce::Justification::centred, false);
            g.setFont (uiFont (9.5f, Face::sans, 0.08f));
            g.drawText ("VOLTS", face.withTrimmedTop (face.getHeight() * 0.62f).withHeight (14.0f), juce::Justification::centred, false);
            g.setColour (red);
            g.setFont (uiFont (5.2f, Face::bold));
            g.drawText ("DC", juce::Rectangle<float> (face.getRight() - 24.0f, zeroY + 6.0f, 14.0f, 6.0f), juce::Justification::centredLeft, false);
            g.drawText ("AC P-P", juce::Rectangle<float> (face.getRight() - 28.0f, zeroY + 12.0f, 26.0f, 6.0f), juce::Justification::centredLeft, false);
            // the card yellows unevenly; the glass throws the reveal's shadow and a faint reflection
            mottle (g, face, 77, 0.05f, 14.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.42f), 0.0f, face.getY(), juce::Colours::transparentBlack, 0.0f, face.getY() + 9.0f, false));
            g.fillRect (face);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.30f), face.getX(), 0.0f, juce::Colours::transparentBlack, face.getX() + 7.0f, 0.0f, false));
            g.fillRect (face);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.22f), face.getRight(), 0.0f, juce::Colours::transparentBlack, face.getRight() - 6.0f, 0.0f, false));
            g.fillRect (face);
            {
                juce::Path streak;
                streak.startNewSubPath (face.getX() + 10.0f, face.getY()); streak.lineTo (face.getX() + 44.0f, face.getY());
                streak.lineTo (face.getX() + 14.0f, face.getBottom()); streak.lineTo (face.getX() - 20.0f, face.getBottom()); streak.closeSubPath();
                g.saveState();
                g.reduceClipRegion (face.toNearestInt());
                g.setColour (juce::Colours::white.withAlpha (0.07f));
                g.fillPath (streak);
                g.fillPath (streak, juce::AffineTransform::translation (52.0f, 0.0f).scaled (0.4f, 1.0f, face.getX() + 62.0f, 0.0f));
                g.restoreState();
            }
        }
    }

    void drawJunctionStrip (juce::Graphics& g) const
    {
        using namespace layout;
        const float cy = (float) faceBottom + (float) kJunctionHeight * 0.5f;
        legendText (g, "JUNCTIONS", X (196.0f), (float) faceBottom + 13.0f, 8.4f, juce::Justification::left);
        for (int i = 0; i < 18; ++i) drawJack (g, { X (junctionX[i]), cy }, 40 + i);
        g.setColour (legend);
        g.fillRect (X (1105.0f) - 0.8f, (float) faceBottom + 12.0f, 1.6f, (float) kJunctionHeight - 22.0f);
        // where the unit carries its maker's logo: the model, and what it is
        // the same type as the SQ-10's: the model in 56, what it is in 23 under it
        const float tx = X (1140.0f), top = (float) faceBottom;
        g.setFont (modelFont (56.0f, 0.02f));
        g.drawText ("MS-50", juce::Rectangle<float> (tx, top + 2.0f, 260.0f, 56.0f), juce::Justification::centredLeft, false);
        g.setFont (legendFont (23.0f).withExtraKerningFactor (0.05f));
        g.drawText ("EXPANDER MODULE", juce::Rectangle<float> (tx + 1.5f, top + 55.0f, 360.0f, 28.0f), juce::Justification::centredLeft, false);
    }

    void drawInterfaceStrip (juce::Graphics& g) const
    {
        using namespace layout;
        const float cy = (float) junctionBottom + (float) kInterfaceHeight * 0.5f + 5.0f;
        // names over what they carry, in type large enough to read at 85%
        const auto text = [&g] (const juce::String& t, float x, float y, float w, bool name, juce::Colour c)
        {
            g.setColour (c);
            g.setFont (name ? uiFont (11.5f, Face::bold, 0.08f) : uiFont (11.0f, Face::sans));
            g.drawText (t, juce::Rectangle<float> (x, y, w, 15.0f), juce::Justification::centredLeft, false);
        };
        const auto note = cn::text.withAlpha (0.9f);
        text ("KEYBOARD", 16.0f, cy - 22.0f, 140.0f, true, cn::accent);
        text ("INTERFACE", 16.0f, cy - 8.0f, 140.0f, true, cn::accent);
        text ("not on the MS-50", 16.0f, cy + 7.0f, 140.0f, false, note);
        int seed = 70;
        for (const auto& j : interfaceJacks)
        {
            drawJack (g, { j.x, cy }, ++seed);
            const char* what = j.jack == ms50::jKbdHzV ? "0 V ~ +8 V" : j.jack == ms50::jKbdOctV ? "1 V / octave" : j.jack == ms50::jKbdTrig ? "to ground"
                             : j.jack == ms50::jKbdWheel ? "0 V ~ +5 V" : j.jack == ms50::jExtOut ? "side-chain L" : j.jack == ms50::jExtTrig ? "side-chain R"
                             : j.jack == ms50::jExtB ? "side-chain 2 L" : j.jack == ms50::jExtC ? "side-chain 2 R" : "to the host";
            text (j.label, j.x + 22.0f, cy - 15.0f, 100.0f, true, cn::text);
            text (what, j.x + 22.0f, cy + 1.0f, 100.0f, false, note);
        }
        g.setColour (cn::rule);
        for (const float x : kInterfaceRules) g.fillRect (x, (float) junctionBottom + 10.0f, 1.0f, (float) kInterfaceHeight - 20.0f);
    }

    Ms50Processor& proc;
    juce::LookAndFeel& menuLook;
    LcdLook lcdLook;
    juce::OwnedArray<juce::ParameterAttachment> knobAttachments;
    float knobValue[ms50::kNumKnobs] = {};
    int scalePos = 2;
    bool trigDown = false, buttonHeld = false;
    juce::MidiKeyboardComponent keyboard;
    juce::ComboBox presets;
    DeckKey previousKey { DeckKey::previous }, nextKey { DeckKey::next }, keysKey { DeckKey::caption, "KEYS" },
            saveKey { DeckKey::plain, "SAVE" }, settingsKey { DeckKey::gear }, menuKey { DeckKey::menu };
    SettingsSheet sheet;
    juce::ParameterAttachment scaleAttachment, trigAttachment;

    ms50::Patch patch;
    int patchSeen = 0;
    int dragJack = -1, dragFrom = -1, dragColour = 0, hoverJack = -1;
    juce::Point<float> dragPos;
    int dragKnob = -1;
    float dragStart = 0.0f, lastY = 0.0f, lastX = 0.0f;

    juce::Image background;
    float backgroundScale = 0.0f;
    juce::String readout;
    int lamps = 0, midiSeen = 0, midiGlow = 0;
    bool midiLit = false;
    float meter = 0.0f;
    bool ready = false;
};

//==============================================================================
contenu::brand::Product ms50Product()
{
    return { "MS-50", "A patchable synthesizer after a 1978 expander module",
             juce::String ("Version ") + JucePlugin_VersionString + "  (" + MS50_COMMIT + ")", contenu::colours::dots::ms50 };
}

Ms50Editor::Ms50Editor (Ms50Processor& p)
    : AudioProcessorEditor (p), processor (p), appWindow (*this, ms50Product())
{
    setLookAndFeel (&brandLook);
    panel = std::make_unique<Panel> (p, brandLook);
    panel->onToggleKeys = [this]
    {
        processor.showKeyboard.store (! processor.showKeyboard.load());
        applyLayout();
    };
    panel->onSave = [this] { promptSavePreset(); };
    panel->onMenu = [this] (juce::Component& target) { showMenu (target); };
    addAndMakeVisible (*panel);

    // Size comes in fixed steps from the menu: host and plugin can disagree on a dragged size, which cuts the picture off.
    setResizable (false, false);
    applyLayout();
    startTimerHz (30);
}

Ms50Editor::~Ms50Editor()
{
    stopTimer();
    panel.reset();
    setLookAndFeel (nullptr);
}

void Ms50Editor::showSettings (bool on) { panel->showSettings (on); }

int Ms50Editor::baseHeight() const
{
    return interfaceBottom + (processor.showKeyboard.load() ? layout::kKeysHeight : 0);
}

void Ms50Editor::applyLayout()
{
    const int h = baseHeight(), w = processor.editorWidth.load();
    panel->setKeysVisible (processor.showKeyboard.load());
    setSize (w, juce::roundToInt ((double) w * h / baseWidth));
    resized();
}

void Ms50Editor::promptSavePreset()
{
    auto* box = new juce::AlertWindow ("Save program", "Name for this patch:", juce::MessageBoxIconType::NoIcon, this);
    box->setLookAndFeel (&brandLook);
    box->addTextEditor ("name", processor.currentUserPreset.isNotEmpty() ? processor.currentUserPreset : juce::String ("My patch"));
    box->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    box->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Ms50Editor> safe (this);
    box->enterModalState (true, juce::ModalCallbackFunction::create ([safe, box] (int result)
    {
        if (result == 1 && safe != nullptr && safe->processor.saveUserPreset (box->getTextEditorContents ("name")))
            safe->panel->refreshPresets();
    }), true);
}

namespace
{
void showLicences (juce::Component* centreAround)
{
    const auto text = juce::String ("MS-50 uses the following third-party components.\n\n"
                                    "JUCE (audio plugin framework)\n"
                                    "VST is a registered trademark of Steinberg Media Technologies GmbH.\n\n"
                                    "Contenu MS-50 is an independent instrument, licensed under the GNU Affero General Public License v3.\n"
                                    "Korg and MS-50 are trademarks of their owner. This plugin is not affiliated with or endorsed by Korg.\n\n"
                                    "------------------------------------------------------------\n")
                      + contenu::brand::fontLicences()
                      + "\n\n------------------------------------------------------------\n"
                        "Passion One (SIL Open Font License 1.1)\n\n"
                      + juce::String::createStringFromData (FontData::PassionOneOFL_txt, FontData::PassionOneOFL_txtSize).trim();
    auto* view = new juce::TextEditor();
    view->setMultiLine (true);
    view->setReadOnly (true);
    view->setScrollbarsShown (true);
    view->setFont (juce::FontOptions (contenu::brand::sans()).withHeight (13.0f));
    view->setColour (juce::TextEditor::backgroundColourId, contenu::colours::editorBg);
    view->setColour (juce::TextEditor::textColourId, contenu::colours::text);
    view->setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    view->setText (text, false);
    view->setSize (640, 520);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (view);
    options.dialogTitle = "Third-party licences";
    options.dialogBackgroundColour = contenu::colours::editorBg;
    options.componentToCentreAround = centreAround;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.launchAsync();
}

// "How this was made": a page of background, opened from the About box.
class StoryPanel : public juce::Component
{
public:
    StoryPanel() { setSize (600, 600); }

    void paint (juce::Graphics& g) override
    {
        using namespace contenu;
        g.fillAll (colours::ink);
        auto area = getLocalBounds().toFloat().reduced (36.0f, 30.0f);
        brand::drawMark (g, area.removeFromTop (34.0f).withWidth (34.0f), colours::paper, colours::dots::ms50);
        area.removeFromTop (14.0f);
        g.setColour (colours::paper);
        g.setFont (uiFont (15.0f, Face::display, 0.24f));
        g.drawText ("HOW MS-50 WAS MADE", area.removeFromTop (22.0f), juce::Justification::left);
        area.removeFromTop (12.0f);

        struct Part { const char* heading; const char* body; };
        static const Part parts[] = {
            { "", "MS-50 was not tuned by ear against recordings. It was built from the instrument's own papers: the service "
                  "schematics of its two boards and the owner's manual. The unit has no processor, so there is no firmware to read." },
            { "THE SOUND", "Each of the seventeen modules was read from the schematic: the sawtooth oscillator behind its Hz/V and "
                           "octave inputs, the diode-bridge filter with the limiter in its feedback, the two envelope generators with "
                           "their timing capacitors, the lamp-and-photocell modulation amplifier, the ring modulator, the clock. Every "
                           "module works in volts, as the circuit does." },
            { "THE CABLES", "Nothing is wired inside, as on the unit. A cable joins two jacks through the resistors the circuit has "
                            "there, so two outputs in one junction share the line the way the hardware does. The keyboard interface "
                            "under the panel stands in for the keyboard the manual connects." },
            { "THE SOUNDS", "The programs are the setting charts of the owner's manual, entered knob by knob and cable by cable as "
                            "printed. A few starting points of our own come first, so a new instance plays." },
            { "THE CHECK", "Tests run with every build and hold the engine to the manual's figures and the schematic's parts: tuning, "
                           "envelope and clock times, the filter singing from PEAK 8, levels at four sample rates. What the papers leave "
                           "open, the filter's range above all, is written down as an estimate, not hidden." },
        };
        for (const auto& part : parts)
        {
            if (part.heading[0] != 0)
            {
                g.setColour (colours::dots::ms50);
                g.setFont (uiFont (9.5f, Face::bold, 0.18f));
                g.drawText (part.heading, area.removeFromTop (16.0f), juce::Justification::left);
                area.removeFromTop (3.0f);
            }
            juce::AttributedString text;
            text.setLineSpacing (4.5f);
            text.append (part.body, uiFont (13.0f, Face::sans), part.heading[0] != 0 ? colours::inkMuted.brighter (0.25f) : colours::paper);
            juce::TextLayout layout;
            layout.createLayout (text, area.getWidth());
            layout.draw (g, area.withHeight (layout.getHeight()));
            area.removeFromTop (layout.getHeight() + 13.0f);
        }
        g.setColour (colours::inkMuted);
        g.setFont (uiFont (11.0f, Face::sans));
        g.drawText ("Made by Contenu, working with Claude. Not affiliated with or endorsed by Korg.", area.removeFromBottom (16.0f), juce::Justification::left);
    }
};

void showStory (juce::Component* centreAround)
{
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new StoryPanel());
    options.dialogTitle = "How MS-50 was made";
    options.dialogBackgroundColour = contenu::colours::ink;
    options.componentToCentreAround = centreAround;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}

// The owner's manual (PDF): next to the plugin (build.cmd), in the data folder (build.sh), or in the repository's docs.
juce::File findManual()
{
    const juce::String name ("MS-50-Manual.pdf");
    auto folder = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    for (int level = 0; level < 6 && folder.isDirectory(); ++level)
    {
        for (const auto& candidate : { folder.getChildFile (name), folder.getChildFile ("docs").getChildFile (name) })
            if (candidate.existsAsFile()) return candidate;
        if (folder.isRoot()) break;
        folder = folder.getParentDirectory();
    }
    // No copy beside the plugin: write out the one that is built in.
    const auto file = Ms50Processor::dataFolder().getChildFile (name);
    if (file.getSize() != (juce::int64) ManualData::MS50Manual_pdfSize)
    {
        file.getParentDirectory().createDirectory();
        file.replaceWithData (ManualData::MS50Manual_pdf, (size_t) ManualData::MS50Manual_pdfSize);
    }
    return file;
}
} // namespace

std::unique_ptr<juce::Component> createMs50StoryPanel() { return std::make_unique<StoryPanel>(); }

Ms50Editor::DarkTheme::DarkTheme() { contenu::colours::applyTheme (true); }

bool Ms50Editor::sizeFits (int percent) const
{
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        return baseWidth * percent / 100 <= display->userArea.getWidth()
            && baseHeight() * percent / 100 <= display->userArea.getHeight();
    return true;
}

// The menu, top right: programs, cables, size, audio settings (app only), manual, About. Nothing that has a key.
void Ms50Editor::showMenu (juce::Component& target)
{
    juce::Component::SafePointer<Ms50Editor> safe (this);
    auto& p = processor;

    juce::PopupMenu size;
    size.setLookAndFeel (&brandLook);
    for (int percent : sizeSteps)
        size.addItem (juce::String (percent) + "%", sizeFits (percent), std::abs (getWidth() - baseWidth * percent / 100) < 4,
                      [safe, percent] { if (safe != nullptr) { safe->processor.editorWidth.store (baseWidth * percent / 100); safe->applyLayout(); } });

    juce::PopupMenu menu;
    menu.setLookAndFeel (&brandLook);
    menu.addItem (p.currentUserPreset.isNotEmpty() ? "Delete program \"" + p.currentUserPreset + "\"..." : juce::String ("Delete program..."),
                  p.currentUserPreset.isNotEmpty(), false, [safe]
    {
        if (safe == nullptr) return;
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete program",
            "\"" + safe->processor.currentUserPreset + "\" is deleted. This cannot be undone.", "Delete", "Cancel", safe.getComponent(),
            juce::ModalCallbackFunction::create ([safe] (int ok)
            {
                if (ok != 0 && safe != nullptr)
                {
                    safe->processor.deleteUserPreset (safe->processor.currentUserPreset);
                    safe->panel->refreshPresets();
                }
            }));
    });
    menu.addItem ("Open programs folder", [] { Ms50Processor::userPresetFolder().createDirectory(); Ms50Processor::userPresetFolder().revealToUser(); });
    menu.addSeparator();
    menu.addItem ("Undo cable change", p.canUndoPatch(), false, [safe] { if (safe != nullptr) safe->processor.undoPatch(); });
    menu.addItem ("Remove all cables", p.getPatch().count > 0, false, [safe] { if (safe != nullptr) safe->processor.setPatch (ms50::Patch()); });
    juce::PopupMenu sq10;
    sq10.addItem ("Pitch and trigger (EXT IN, EXT TRIG)", [safe] { if (safe != nullptr) safe->processor.patchForSq10 (false); });
    sq10.addItem ("Three channels (adds B to cutoff, C to VCA)", [safe] { if (safe != nullptr) safe->processor.patchForSq10 (true); });
    menu.addSubMenu ("Patch for SQ-10", sq10);
    menu.addSeparator();
    menu.addSubMenu ("Size", size);
    menu.addSeparator();
    contenu::standalone::addMenuItems (menu, ms50Product(), this);   // the standalone app only
    menu.addSeparator();
    menu.addItem ("Owner's manual", [safe]
    {
        if (const auto manual = findManual(); manual.existsAsFile()) manual.startAsProcess();
        else if (safe != nullptr)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Owner's manual",
                                                    "The owner's manual could not be written to the data folder.", "OK", safe.getComponent());
    });
    menu.addItem ("About MS-50", [safe]
    {
        if (safe == nullptr) return;
        contenu::brand::showAbout (ms50Product(), safe.getComponent(), [safe] { showLicences (safe.getComponent()); }, [safe] { showStory (safe.getComponent()); });
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
}

void Ms50Editor::resized()
{
    if (panel == nullptr) return;
    const float scale = (float) getWidth() / (float) baseWidth;
    panel->setTransform (juce::AffineTransform::scale (scale));
    panel->setBounds (0, 0, baseWidth, baseHeight());
    processor.editorWidth.store (getWidth());
}

void Ms50Editor::timerCallback() { panel->tick(); }

#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
// Panel coordinates (1000 x 1815), fitted to the drill layer of the panel file.
constexpr float PW = 1000.0f, PH = 1815.0f;
const float COLX[5] = { 132.6f, 316.2f, 499.9f, 683.5f, 867.2f };
constexpr float CV_Y = 1362.3f, JACK_Y = 1568.5f, TRIM_Y = 1138.4f;
const juce::Colour TEAL (0xff2fb8c4), ORANGE (0xfff0993c), RED (0xffdc3b63), MINT (0xff5ef2c8), LILAC (0xffa98bff), GREEN (0xff7ee0a8);
const juce::Colour TCOL[3] = { TEAL, ORANGE, RED };

void drawGlow (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float alpha, float ringWidth)
{
    if (alpha <= 0.01f) return;
    for (int k = 4; k >= 1; --k)
    {
        g.setColour (c.withAlpha (alpha * 0.12f));
        g.drawEllipse (r.expanded ((float) k * ringWidth * 0.6f), ringWidth * 1.2f);
    }
    g.setColour (c.withAlpha (alpha));
    g.drawEllipse (r, ringWidth);
}

void drawLed (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float level)
{
    if (level <= 0.01f) return;
    juce::ColourGradient glow (c.withAlpha (0.55f * level), r.getCentreX(), r.getCentreY(),
                               c.withAlpha (0.0f), r.getCentreX() + r.getWidth() * 1.4f, r.getCentreY(), true);
    g.setGradientFill (glow);
    g.fillEllipse (r.expanded (r.getWidth() * 1.2f));
    juce::ColourGradient dome (juce::Colours::white.withAlpha (level), r.getX() + r.getWidth() * 0.45f, r.getY() + r.getHeight() * 0.4f,
                               c.withAlpha (level), r.getRight(), r.getBottom(), true);
    g.setGradientFill (dome);
    g.fillEllipse (r);
}
}

/* ---------------- knob drawing ---------------- */
void PanelLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    const bool trim = s.getProperties()["trim"];
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float d = r.getWidth();
    const auto c = r.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // drop shadow
    g.setColour (juce::Colours::black.withAlpha (0.38f));
    g.fillEllipse (r.translated (0.0f, d * 0.06f).expanded (d * 0.02f));

    // skirt
    juce::ColourGradient skirt (juce::Colour (0xff2c2d31), c.x, c.y - d * 0.3f, juce::Colour (0xff0d0d0f), c.x, c.y + d * 0.5f, false);
    g.setGradientFill (skirt);
    g.fillEllipse (r);

    if (! trim)
    {
        // ribbed windows around the skirt, turning with the knob
        g.setColour (juce::Colour (0xff5d5f63).withAlpha (0.85f));
        for (int i = 0; i < 8; ++i)
        {
            const float a0 = angle + (float) i * juce::MathConstants<float>::twoPi / 8.0f + 0.14f;
            juce::Path seg;
            seg.addCentredArc (c.x, c.y, d * 0.36f, d * 0.36f, 0.0f, a0, a0 + 0.42f, true);
            g.strokePath (seg, juce::PathStrokeType (d * 0.075f));
        }
    }
    // highlight
    juce::ColourGradient hl (juce::Colours::white.withAlpha (0.26f), c.x - d * 0.16f, c.y - d * 0.28f,
                             juce::Colours::white.withAlpha (0.0f), c.x, c.y, true);
    g.setGradientFill (hl);
    g.fillEllipse (r);

    // cap
    const auto cap = r.reduced (d * (trim ? 0.12f : 0.205f));
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (cap.translated (0.0f, d * 0.02f));
    if (trim)
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff45484e), cap.getX() + cap.getWidth() * 0.4f, cap.getY() + cap.getHeight() * 0.3f,
                                                 juce::Colour (0xff0f1012), cap.getRight(), cap.getBottom(), true));
    else
    {
        juce::ColourGradient cg (juce::Colours::white, cap.getX() + cap.getWidth() * 0.4f, cap.getY() + cap.getHeight() * 0.3f,
                                 juce::Colour (0xffc9cdd3), cap.getRight(), cap.getBottom(), true);
        cg.addColour (0.4, juce::Colour (0xfff7f8fa));
        g.setGradientFill (cg);
    }
    g.fillEllipse (cap);

    // pointer
    const float pw = d * (trim ? 0.09f : 0.15f);
    const float pl = d * (trim ? 0.40f : 0.46f);
    juce::Path ptr;
    ptr.addRoundedRectangle (-pw * 0.5f, -d * 0.5f + d * (trim ? 0.07f : 0.015f), pw, pl, pw * 0.2f);
    ptr.applyTransform (juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillPath (ptr, juce::AffineTransform::translation (0.0f, d * 0.012f));
    g.setColour (s.isMouseOverOrDragging() ? juce::Colour (0xffd8fbf2) : juce::Colour (0xfff4f5f7));
    g.fillPath (ptr);
}

/* ---------------- editor ---------------- */
ShimmersEditor::ShimmersEditor (ShimmersProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    panelImage = juce::ImageCache::getFromMemory (BinaryData::panel_jpg, BinaryData::panel_jpgSize);

    auto addKnob = [&] (const char* id, float x, float y, float r, bool trim)
    {
        auto k = std::make_unique<Knob>();
        k->x = x; k->y = y; k->r = r; k->trim = trim;
        auto& s = k->slider;
        s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::degreesToRadians (-150.0f), juce::degreesToRadians (150.0f), true);
        s.setLookAndFeel (&lnf);
        s.getProperties().set ("trim", trim);
        s.setPopupDisplayEnabled (true, true, this);
        s.setDoubleClickReturnValue (true, trim ? 0.0 : 0.5);
        s.setMouseDragSensitivity (220);
        addAndMakeVisible (s);
        k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s);
        knobs.push_back (std::move (k));
    };
    addKnob ("frequency", 266.6f, 471.5f, 128.0f, false);
    addKnob ("structure", 733.0f, 471.6f, 128.0f, false);
    addKnob ("brightness", 163.5f, 855.8f, 104.0f, false);
    addKnob ("damping", 499.6f, 855.7f, 104.0f, false);
    addKnob ("position", 836.1f, 855.8f, 104.0f, false);
    const char* trims[5] = { "trimBrightness", "trimFm", "trimDamping", "trimStructure", "trimPosition" };
    for (int i = 0; i < 5; ++i) addKnob (trims[i], COLX[i], TRIM_Y, 58.0f, true);

    auto addHot = [&] (float x, float y, float r, std::function<void()> fn, const juce::String& tip) -> HotSpot*
    {
        auto h = std::make_unique<HotSpot>();
        h->onClick = std::move (fn);
        h->setTitle (tip);
        h->setHelpText (tip);
        addAndMakeVisible (*h);
        hotPos.emplace_back (h.get(), x, y, r);
        hots.push_back (std::move (h));
        return hots.back().get();
    };
    const float polys[3] = { 0.0f, 1.0f, 2.0f };   // choice indices for 1 / 2 / 4 voices
    addHot (105.1f, 226.7f, 36.0f, [this] { setParam ("polyphony", (float) (((int) getParam ("polyphony") + 1) % 3)); }, "Polyphony 1 / 2 / 4");
    for (int i = 0; i < 3; ++i)
        addHot (260.0f + 56.5f * (float) i, 228.0f, 26.0f, [this, v = polys[i]] { setParam ("polyphony", v); }, "Polyphony");
    auto* modelBtn = addHot (894.8f, 226.8f, 36.0f, [this]
    {
        if (getParam ("stringSynth") > 0.5f) setParam ("fx", (float) (((int) getParam ("fx") + 1) % 6));
        else setParam ("model", (float) (((int) getParam ("model") + 1) % 6));
    }, "Model (hold for the string synth)");
    modelBtn->onLongPress = [this] { setParam ("stringSynth", getParam ("stringSynth") > 0.5f ? 0.0f : 1.0f); };
    const float iconX[3] = { 627.0f, 683.0f, 739.0f };
    for (int i = 0; i < 3; ++i)
        addHot (iconX[i], 228.0f, 26.0f, [this, i]
        {
            const bool synth = getParam ("stringSynth") > 0.5f;
            const auto id = synth ? juce::String ("fx") : juce::String ("model");
            const int cur = (int) getParam (id);
            setParam (id, (float) (cur % 3 == i ? (cur + 3) % 6 : i));
        }, "Model");
    addHot (COLX[0], JACK_Y, 48.0f, [this] { proc.strumRequest.store (true); }, "Strum");
    addHot (COLX[1], JACK_Y, 48.0f, [this] { proc.knobPitchRequest.store (true); }, "Back to the FREQUENCY knob pitch");
    addHot (COLX[2], JACK_Y, 48.0f, [this] { setParam ("audioIn", getParam ("audioIn") > 0.5f ? 0.0f : 1.0f); }, "Audio input excites the resonator");
    addHot (COLX[3], JACK_Y, 48.0f, [this] { setParam ("odd", getParam ("odd") > 0.5f ? 0.0f : 1.0f); }, "ODD output");
    addHot (COLX[4], JACK_Y, 48.0f, [this] { setParam ("even", getParam ("even") > 0.5f ? 0.0f : 1.0f); }, "EVEN output");

    setResizable (true, true);
    setResizeLimits (260, (int) (260 * PH / PW), 1000, (int) (1000 * PH / PW));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio (PW / PH);
    setSize (380, (int) (380 * PH / PW));
    startTimerHz (30);
}

ShimmersEditor::~ShimmersEditor()
{
    for (auto& k : knobs) k->slider.setLookAndFeel (nullptr);
}

juce::Rectangle<float> ShimmersEditor::panelCircle (float x, float y, float r) const
{
    const float sx = (float) getWidth() / PW, sy = (float) getHeight() / PH;
    return { (x - r) * sx, (y - r) * sy, 2.0f * r * sx, 2.0f * r * sy };
}

void ShimmersEditor::resized()
{
    for (auto& k : knobs)
        k->slider.setBounds (panelCircle (k->x, k->y, k->r).toNearestInt());
    for (auto& [h, x, y, r] : hotPos)
        h->setBounds (panelCircle (x, y, r).toNearestInt());
}

void ShimmersEditor::setParam (const juce::String& id, float plainValue)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
        prm->endChangeGesture();
    }
    repaint();
}

float ShimmersEditor::getParam (const juce::String& id) const
{
    if (auto* v = proc.apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

void ShimmersEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.fillAll (juce::Colour (0xff0a1226));
    g.drawImage (panelImage, b, juce::RectanglePlacement::stretchToFit);
    const float s = b.getWidth() / PW;

    // jacks
    auto jack = [&] (float x, float y)
    {
        const auto r = panelCircle (x, y, 54.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (r.translated (0.0f, 4.0f * s));
        juce::ColourGradient nut (juce::Colour (0xfff2f4f7), r.getX() + r.getWidth() * 0.35f, r.getY() + r.getHeight() * 0.28f,
                                  juce::Colour (0xff9aa1aa), r.getRight(), r.getBottom(), true);
        g.setGradientFill (nut);
        g.fillEllipse (r);
        g.setColour (juce::Colour (0xff8a9099).withAlpha (0.8f));
        for (int i = 0; i < 40; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 40.0f;
            const auto c = r.getCentre();
            g.drawLine (c.x + std::cos (a) * r.getWidth() * 0.33f, c.y + std::sin (a) * r.getWidth() * 0.33f,
                        c.x + std::cos (a) * r.getWidth() * 0.5f, c.y + std::sin (a) * r.getWidth() * 0.5f, juce::jmax (0.6f, 1.6f * s));
        }
        g.setColour (juce::Colour (0xffe4e7eb));
        g.fillEllipse (r.reduced (r.getWidth() * 0.19f));
        g.setColour (juce::Colour (0xff17181b));
        g.fillEllipse (r.reduced (r.getWidth() * 0.29f));
        g.setColour (juce::Colour (0xff030303));
        g.fillEllipse (r.reduced (r.getWidth() * 0.31f));
    };
    for (float x : COLX) { jack (x, CV_Y); jack (x, JACK_Y); }

    // push buttons
    for (auto pt : { juce::Point<float> (105.1f, 226.7f), juce::Point<float> (894.8f, 226.8f) })
    {
        const auto r = panelCircle (pt.x, pt.y, 32.0f);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillEllipse (r.translated (0.0f, 4.0f * s));
        juce::ColourGradient bg (juce::Colour (0xff55585e), r.getX() + r.getWidth() * 0.4f, r.getY() + r.getHeight() * 0.32f,
                                 juce::Colour (0xff08090a), r.getRight(), r.getBottom(), true);
        g.setGradientFill (bg);
        g.fillEllipse (r);
    }
    // LED domes
    for (auto pt : { juce::Point<float> (194.3f, 224.4f), juce::Point<float> (805.6f, 224.4f) })
    {
        const auto r = panelCircle (pt.x, pt.y, 14.0f);
        juce::ColourGradient dome (juce::Colours::white, r.getX() + r.getWidth() * 0.4f, r.getY() + r.getHeight() * 0.34f,
                                   juce::Colour (0xffaaa498), r.getRight(), r.getBottom(), true);
        g.setGradientFill (dome);
        g.fillEllipse (r);
    }
    // charcoal knurled screws
    const float screwA[4] = { 13.0f, -21.0f, 37.0f, -4.0f };
    const juce::Point<float> screws[4] = { { 105.8f, 41.5f }, { 895.2f, 41.5f }, { 105.9f, 1771.7f }, { 895.2f, 1771.5f } };
    for (int i = 0; i < 4; ++i)
    {
        const auto r = panelCircle (screws[i].x, screws[i].y, 30.0f);
        const auto c = r.getCentre();
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillEllipse (r.translated (0.0f, 3.0f * s));
        g.setColour (juce::Colour (0xff2c2e32));
        g.fillEllipse (r);
        g.setColour (juce::Colour (0xff4a4d53));
        for (int k = 0; k < 40; ++k)
        {
            const float a = (float) k * juce::MathConstants<float>::twoPi / 40.0f;
            g.drawLine (c.x + std::cos (a) * r.getWidth() * 0.3f, c.y + std::sin (a) * r.getWidth() * 0.3f,
                        c.x + std::cos (a) * r.getWidth() * 0.5f, c.y + std::sin (a) * r.getWidth() * 0.5f, juce::jmax (0.5f, 1.4f * s));
        }
        const auto head = r.reduced (r.getWidth() * 0.24f);
        juce::ColourGradient hg (juce::Colour (0xff6a6d73), head.getX() + head.getWidth() * 0.4f, head.getY() + head.getHeight() * 0.32f,
                                 juce::Colour (0xff18191c), head.getRight(), head.getBottom(), true);
        g.setGradientFill (hg);
        g.fillEllipse (head);
        const float a = juce::degreesToRadians (screwA[i] * 2.0f);
        g.setColour (juce::Colour (0xff070708));
        for (float rot : { a, a + juce::MathConstants<float>::halfPi })
        {
            juce::Path slot;
            slot.addRoundedRectangle (-head.getWidth() * 0.31f, -head.getWidth() * 0.08f, head.getWidth() * 0.62f, head.getWidth() * 0.16f, 1.0f);
            g.fillPath (slot, juce::AffineTransform::rotation (rot).translated (c.x, c.y));
        }
    }

    // title and licence credit
    g.setColour (juce::Colour (0xff2a2d33));
    g.setFont (juce::Font (juce::FontOptions (74.0f * s, juce::Font::plain)));
    g.drawFittedText ("Shimmers", juce::Rectangle<int> (0, (int) (8.0f * s), getWidth(), (int) (90.0f * s)), juce::Justification::centred, 1);
    g.setColour (juce::Colour (0xff6b6f78));
    g.setFont (juce::Font (juce::FontOptions (15.0f * s)));
    g.drawFittedText (juce::CharPointer_UTF8 ("Panel design & DSP: Rings by \xc3\x89milie Gillet \xc2\xb7 art CC BY-SA 3.0 \xc2\xb7 code MIT"),
                      juce::Rectangle<int> ((int) (150 * s), (int) (1722 * s), (int) (700 * s), (int) (26 * s)), juce::Justification::centred, 1);
}

void ShimmersEditor::paintOverChildren (juce::Graphics& g)
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const bool blink = ((int) (now / 260.0)) % 2 == 0;
    const bool synth = getParam ("stringSynth") > 0.5f;
    const int poly = (int) getParam ("polyphony");
    const int model = (int) getParam (synth ? "fx" : "model");
    const float s = (float) getWidth() / PW;

    drawLed (g, panelCircle (194.3f, 224.4f, 14.0f), TCOL[juce::jlimit (0, 2, poly)], 1.0f);
    const float modelLevel = synth ? (((int) (now / 130.0)) % 2 ? 1.0f : 0.25f) : (model >= 3 ? (blink ? 1.0f : 0.15f) : 1.0f);
    drawLed (g, panelCircle (805.6f, 224.4f, 14.0f), TCOL[model % 3], modelLevel);

    for (int i = 0; i < 3; ++i)
    {
        if (i == poly) drawGlow (g, panelCircle (260.0f + 56.5f * (float) i, 228.0f, 25.0f), TCOL[i], 0.9f, 3.2f * s);
        const float iconX[3] = { 627.0f, 683.0f, 739.0f };
        if (i == model % 3) drawGlow (g, panelCircle (iconX[i], 228.0f, 25.0f), synth ? LILAC : TCOL[i], 0.9f, 3.2f * s);
    }

    // LFO glow on the CV jacks, depth = trimmer amount
    const char* trims[5] = { "trimBrightness", "trimFm", "trimDamping", "trimStructure", "trimPosition" };
    const float lfo = proc.lfoValue.load();
    for (int i = 0; i < 5; ++i)
    {
        const float d = getParam (trims[i]);
        const float a = std::abs (d) * (0.35f + 0.65f * (lfo * (d >= 0 ? 1.0f : -1.0f) * 0.5f + 0.5f));
        drawGlow (g, panelCircle (COLX[i], CV_Y, 46.0f), d >= 0 ? MINT : juce::Colour (0xffff8fd1), a, 4.5f * s);
    }
    // bottom jacks
    const float strumAlpha = (float) juce::jlimit (0.0, 1.0, 1.0 - (now - flashTime) / 220.0);
    drawGlow (g, panelCircle (COLX[0], JACK_Y, 46.0f), GREEN, strumAlpha, 4.5f * s);
    if (proc.noteMode.load()) drawGlow (g, panelCircle (COLX[1], JACK_Y, 46.0f), TEAL, 0.9f, 4.5f * s);
    if (getParam ("audioIn") > 0.5f && proc.hasAudioInput()) drawGlow (g, panelCircle (COLX[2], JACK_Y, 46.0f), ORANGE, 0.9f, 4.5f * s);
    if (getParam ("odd") > 0.5f) drawGlow (g, panelCircle (COLX[3], JACK_Y, 46.0f), MINT, 0.9f, 4.5f * s);
    if (getParam ("even") > 0.5f) drawGlow (g, panelCircle (COLX[4], JACK_Y, 46.0f), LILAC, 0.9f, 4.5f * s);
}

void ShimmersEditor::timerCallback()
{
    const int f = proc.strumFlash.load();
    if (f != lastFlash) { lastFlash = f; flashTime = juce::Time::getMillisecondCounterHiRes(); }
    repaint();
}

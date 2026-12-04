#include "SimpleView.h"
#include "Look.h"

using namespace comp;

namespace
{
namespace col
{
    const juce::Colour bgTop { 0xffd3d5d7 }, bgBottom { 0xffbcbfc2 };
    const juce::Colour line { 0xff979a9e }, lineDark { 0xff74777b };
    const juce::Colour text { 0xff26282a }, label { 0xff3a3d40 }, dim { 0xff62666a };
    const juce::Colour btnOff { 0xffe9eaeb }, btnOn { 0xffeea548 };
    const juce::Colour strip { 0xffaeb1b4 };
    const juce::Colour vuFace { 0xfff4e2b0 }, vuInk { 0xff2a2216 }, red { 0xffc8321e };
    const juce::Colour screen { 0xff1c1e20 }, amber { 0xffeea548 };
}

juce::Rectangle<float> rf (float x, float y, float w, float h) { return { x, y, w, h }; }

// Seuils de la vue Graph et du vu-mètre
constexpr float graphLo = -60.0f, graphHi = 0.0f;

float vuPos (float gr)   // 0 (−50 dB) … 1 (0 dB), échelle resserrée vers la gauche comme sur Logic
{
    const float d = juce::jlimit (0.0f, 50.0f, -gr);
    return 1.0f - std::log10 (1.0f + d) / std::log10 (51.0f);
}
} // namespace

// ================= Boutons rotatifs façon Logic =================

struct SimpleView::KnobLook : public juce::LookAndFeel_V4
{
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override
    {
        const auto b = juce::Rectangle<int> (x, y, w, h).toFloat();
        const auto c = b.getCentre();
        const float r = juce::jmin (b.getWidth(), b.getHeight()) / 2 - 5.0f;
        const float ang = a0 + pos * (a1 - a0);

        // graduations
        g.setColour (col::lineDark);
        for (int i = 0; i <= 10; ++i)
        {
            const float a = a0 + (float) i / 10.0f * (a1 - a0);
            const auto p0 = c.getPointOnCircumference (r + 1.5f, a), p1 = c.getPointOnCircumference (r + 4.5f, a);
            g.drawLine ({ p0, p1 }, i == 0 || i == 10 ? 1.4f : 0.9f);
        }
        // anneau de valeur
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r - 1.0f, r - 1.0f, 0, a0, ang, true);
        g.setColour (col::amber);
        g.strokePath (arc, juce::PathStrokeType (2.6f));

        // corps
        const float rb = r - 4.0f;
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillEllipse (c.x - rb, c.y - rb + 1.5f, 2 * rb, 2 * rb);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff55585c), c.x, c.y - rb, juce::Colour (0xff1c1d1f), c.x, c.y + rb, false));
        g.fillEllipse (c.x - rb, c.y - rb, 2 * rb, 2 * rb);
        g.setColour (juce::Colour (0xff0e0f10));
        g.drawEllipse (c.x - rb, c.y - rb, 2 * rb, 2 * rb, 1.0f);
        // pointeur
        g.setColour (juce::Colours::white);
        g.drawLine ({ c.getPointOnCircumference (rb * 0.35f, ang), c.getPointOnCircumference (rb * 0.92f, ang) }, 2.2f);
    }
};

// ================= Construction =================

SimpleView::SimpleView (CompProcessor& p) : proc (p), knobLook (std::make_unique<KnobLook>())
{
    model = proc.model();
    rebuild();
    startTimerHz (30);
}

SimpleView::~SimpleView()
{
    stopTimer();
    att.clear();
    for (auto& k : knobs) k.s->setLookAndFeel (nullptr);
}

void SimpleView::setModel (Model m)
{
    if (m == model) { repaint(); return; }
    model = m;
    rebuild();
}

void SimpleView::addKnob (int param, juce::Point<float> c, float r, const char* label)
{
    Knob k { param, juce::String::fromUTF8 (label), std::make_unique<juce::Slider>() };
    auto& s = *k.s;
    s.setLookAndFeel (knobLook.get());
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    s.setMouseDragSensitivity (220);
    const float d = 2 * (r + 5.0f);
    s.setBounds (juce::Rectangle<float> (d, d).withCentre (c).toNearestInt());
    addAndMakeVisible (s);
    att.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, spec (param).id, s));
    s.setDoubleClickReturnValue (true, spec (param).def);
    s.setPopupDisplayEnabled (false, false, nullptr);
    knobs.push_back (std::move (k));
}

void SimpleView::addButtons (int param, juce::Rectangle<float> area, const juce::StringArray& texts,
                             const std::vector<float>& values, bool vertical)
{
    const int n = texts.size();
    const float gap = 3.0f;
    for (int i = 0; i < n; ++i)
    {
        juce::Rectangle<float> r;
        if (vertical)
        {
            const float h = (area.getHeight() - gap * (float) (n - 1)) / (float) n;
            r = { area.getX(), area.getY() + (float) i * (h + gap), area.getWidth(), h };
        }
        else
        {
            const float w = (area.getWidth() - gap * (float) (n - 1)) / (float) n;
            r = { area.getX() + (float) i * (w + gap), area.getY(), w, area.getHeight() };
        }
        zones.push_back ({ r, param, values[(size_t) i], false, texts[i] });
    }
}

void SimpleView::addToggle (int param, juce::Rectangle<float> r, const char* text)
{
    zones.push_back ({ r, param, 1.0f, true, juce::String::fromUTF8 (text) });
}

void SimpleView::addCaption (juce::Rectangle<float> r, const juce::String& text)
{
    captions.push_back ({ r, text });
}

static bool usesLink (Model m)
{
    return m == Model::A2500 || m == Model::BusCompG || m == Model::DB160X || m == Model::PressorX || m == Model::VariMuV;
}

void SimpleView::rebuild()
{
    att.clear();
    for (auto& k : knobs) { k.s->setLookAndFeel (nullptr); removeChildComponent (k.s.get()); }
    knobs.clear();
    zones.clear();
    captions.clear();
    hover = -1;

    // --- onglets des modèles (2 rangées de 8) ---
    {
        const float x0 = 16, w = (1054.0f - 7 * 6) / 8;
        for (int i = 0; i < numModels; ++i)
        {
            const auto r = rf (x0 + (float) (i % 8) * (w + 6), 10 + (float) (i / 8) * 30, w, 24);
            Zone z { r, -1, (float) i, false, juce::String::fromUTF8 (info ((Model) i).name) };
            z.action = 1;
            zones.push_back (z);
        }
    }

    // --- Input / Output gain ---
    addCaption (rf (6, 82, 92, 14), "INPUT GAIN");
    addKnob (pTrimIn, { 52, 396 }, 22, "");
    addCaption (rf (988, 82, 92, 14), "OUTPUT GAIN");
    addKnob (pTrimOut, { 1034, 396 }, 22, "");

    // --- Meter / Graph ---
    {
        Zone a { rf (350, 82, 80, 20), -1, 0, false, "METER" }; a.action = 2; zones.push_back (a);
        Zone b { rf (430, 82, 80, 20), -1, 0, false, "GRAPH" }; b.action = 3; zones.push_back (b);
    }

    // --- réglages principaux ---
    addKnob (pThreshold, { 230, 298 }, 24, "THRESHOLD");
    addKnob (pRatio,     { 350, 298 }, 24, "RATIO");
    addKnob (pOutput,    { 470, 298 }, 24, "MAKE UP");
    addCaption (rf (560, 262, 100, 14), "AUTO GAIN");
    addToggle (pAutoGain, rf (570, 286, 80, 24), "ON");

    addKnob (pKnee,    { 230, 388 }, 24, "KNEE");
    addKnob (pAttack,  { 350, 388 }, 24, "ATTACK");
    addKnob (pRelease, { 470, 388 }, 24, "RELEASE");
    addCaption (rf (560, 352, 100, 14), "AUTO RELEASE");
    addToggle (pAutoRelease, rf (570, 376, 80, 24), "AUTO");

    // --- Side Chain / Output ---
    {
        Zone a { rf (777, 82, 100, 20), -1, 0, false, "SIDE CHAIN" }; a.action = 4; zones.push_back (a);
        Zone b { rf (877, 82, 100, 20), -1, 0, false, "OUTPUT" }; b.action = 5; zones.push_back (b);
    }
    if (! proc.scView)
    {
        addCaption (rf (780, 114, 90, 14), "LIMITER");
        addToggle (pLimOn, rf (788, 136, 70, 24), "ON");
        addKnob (pLimCeil, { 928, 150 }, 21, "THRESHOLD");

        addCaption (rf (780, 202, 200, 14), "DISTORTION");
        addButtons (pDist, rf (784, 222, 194, 24), { "OFF", "SOFT", "HARD", "CLIP" }, { 0, 1, 2, 3 });

        addKnob (pMix, { 880, 312 }, 30, "MIX");
        addCaption (rf (790, 346, 50, 12), "INPUT");
        addCaption (rf (920, 346, 50, 12), "OUTPUT");
    }
    else
    {
        addCaption (rf (780, 114, 200, 14), "SOURCE");
        addButtons (pScExt, rf (784, 134, 194, 24), { "INTERNE", "EXTERNE" }, { 0, 1 });
        addCaption (rf (780, 172, 200, 14), "FILTRE");
        addButtons (pScFilt, rf (784, 192, 194, 24), { "OFF", "HP", "LP", "BP" }, { 0, 1, 2, 3 });
        addKnob (pScFreq, { 830, 268 }, 22, "FREQUENCY");
        addKnob (pScHpf,  { 932, 268 }, 22, "HPF");
        addToggle (pScListen, rf (790, 360, 80, 24), "LISTEN");
        if (usesLink (model)) addKnob (pLink, { 932, 372 }, 22, "LINK");
    }

    // --- réglages propres au modèle ---
    {
        float x = 214;
        auto buttons = [&] (int param, const char* caption, juce::StringArray t, std::vector<float> v, float bw = 56)
        {
            const float w = bw * (float) t.size() + 3 * (float) (t.size() - 1);
            addCaption (rf (x, 462, w, 14), juce::String::fromUTF8 (caption));
            addButtons (param, rf (x, 484, w, 24), t, v);
            x += w + 22;
        };
        auto toggle = [&] (int param, const char* caption, const char* text, float w = 74)
        {
            addCaption (rf (x, 462, w, 14), juce::String::fromUTF8 (caption));
            addToggle (param, rf (x, 484, w, 24), text);
            x += w + 22;
        };
        auto knob = [&] (int param, const char* label)
        {
            addKnob (param, { x + 34, 498 }, 16, label);
            x += 68 + 16;
        };
        auto limit = [&] { buttons (pLimit, "MODE", { "COMPRESS", "LIMIT" }, { 0, 1 }, 74); };

        switch (model)
        {
            case Model::FET76:   toggle (pFetAll, "ALL BUTTONS", "ON"); break;
            case Model::Opto2A:  limit(); knob (pEmphasis, "EMPHASIS (R37)"); break;
            case Model::Opto3A:  limit(); toggle (pHfRolloff, "HF ROLLOFF", "ON"); knob (pEmphasis, "HF EMPHASIS"); break;
            case Model::TubeOneB:
                buttons (pArSelect, "ATTACK / RELEASE", { "FIXED", "MANUAL", "FIX / MAN" }, { 0, 1, 2 }, 70);
                break;
            case Model::A2500:
                buttons (pPunch, "THRUST", { "NORM", "MED", "LOUD" }, { 0, 2, 3 });
                buttons (pFeedback, "TYPE", { "NEW", "OLD" }, { 0, 1 });
                break;
            case Model::PressorX:
                buttons (pDetector, "DETECTOR", { "OFF", "HP 100", "BAND" }, { 0, 1, 2 }, 52);
                toggle (pFetAll, "BRITISH MODE", "ON", 70);
                toggle (pDist2, "DIST 2", "ON", 56);
                toggle (pDist3, "DIST 3", "ON", 56);
                break;
            case Model::Fair670:
            {
                const float w = 6 * 34 + 15;
                addCaption (rf (x, 462, w, 14), "TIME CONSTANT");
                for (int i = 0; i < 6; ++i)
                {
                    Zone z { rf (x + (float) i * 37, 484, 34, 24), pTimeConst, (float) (i + 1), false, juce::String (i + 1) };
                    z.action = 6;
                    zones.push_back (z);
                }
                x += w + 22;
                limit();
                knob (pInput, "INPUT");
                break;
            }
            case Model::VariMuV:
                limit();
                toggle (pHfRolloff, "HP SC", "100 Hz");
                knob (pInput, "INPUT");
                break;
            case Model::ShadowMaster:
                knob (pOptThr, "OPTICAL");
                buttons (pXfmr, "TRANSFORMER", { "NICKEL", "IRON", "STEEL" }, { 0, 1, 2 }, 62);
                knob (pInput, "INPUT");
                break;
            case Model::N3309:
                toggle (pLimit, "LIMITER", "ON");
                knob (pLimLevel, "LIMIT LEVEL");
                toggle (pSlowAttack, "ATTACK", "SLOW");
                break;
            case Model::RCRen:
                buttons (pBehavior, "BEHAVIOR", { "ELECTRO", "OPTO" }, { 0, 1 }, 66);
                buttons (pCharacter, "CHARACTER", { "WARM", "SMOOTH" }, { 0, 1 }, 66);
                break;
            case Model::ZenerX:
                buttons (pZenerMode, "MODE", { "COMP 1", "COMP 2", "LIMIT" }, { 0, 1, 2 }, 62);
                knob (pThd, "THD");
                break;
            case Model::ProCX:
                buttons (pProMode, "STYLE", { "CLEAN", "CLASSIC", "BUS", "PUNCH", "OPTO", "VOCAL", "MASTER", "PUMP" },
                         { 0, 1, 2, 3, 4, 5, 6, 7 }, 50);
                buttons (pDetector, "DETECTOR", { "PEAK", "RMS" }, { 0, 1 }, 46);
                knob (pInput, "INPUT");
                break;
            case Model::RCVox:
                buttons (pVoxMode, "MODE", { "VOX", "CLEAN", "SMOOTH", "PUNCH" }, { 0, 1, 2, 3 });
                knob (pGate, "GATE");
                toggle (pDeEss, "DE-ESSER", "ON");
                knob (pDeEssFreq, "FREQ");
                knob (pAir, "AIR");
                break;
            default: break;
        }
    }
    repaint();
}

void SimpleView::resized() {}

// ================= Valeurs affichées =================

static juce::String fmtMs (float ms)
{
    if (ms >= 1000.0f) return juce::String (ms / 1000.0f, 2) + " s";
    if (ms >= 10.0f) return juce::String (juce::roundToInt (ms)) + " ms";
    if (ms >= 1.0f) return juce::String (ms, 1) + " ms";
    return juce::String (ms, 2) + " ms";
}

static juce::String fmtHz (float hz)
{
    return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
}

static juce::String fmtDb (float db, bool sign = true)
{
    return (sign && db > 0.05f ? "+" : "") + juce::String (db, 1) + " dB";
}

juce::String SimpleView::valueText (int p) const
{
    // la valeur que le modèle utilise vraiment (crans, bornes, temps fixes)
    const Values v = proc.values();
    const Eff e = interpret (model, v);
    switch (p)
    {
        case pThreshold: return fmtDb (e.thresholdDb, false);
        case pRatio:     if (model == Model::PressorX && e.ratio >= 999.0f) return juce::String ("Nuke");
                         if (model == Model::PressorX && e.detector == Detector::Opto) return "10 : 1 Opto";
                         if (e.slope < -1.001f) return juce::String (-1.0f / (-1.0f - e.slope), 1) + " : 1";
                         return e.ratio >= 999.0f ? juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x9e : 1"))
                                                  : juce::String (e.ratio, e.ratio < 10 ? 1 : 0) + " : 1";
        case pKnee:      return juce::String (e.kneeDb, 1) + " dB";
        case pAttack:    return e.attackProgram ? juce::String ("Programme") : fmtMs (e.attackMs);
        case pRelease:   if (e.releaseRateDbS > 0) return juce::String (juce::roundToInt (e.releaseRateDbS)) + " dB/s";
                         return (e.autoRelease && v.on (pAutoRelease)) ? "Auto" : fmtMs (e.releaseMs);
        case pOutput:    return fmtDb (e.outputDb);
        case pScFreq:    return fmtHz (v[p]);
        case pScHpf:     return v[p] < 10.0f ? juce::String ("Off") : fmtHz (v[p]);
        case pDeEssFreq: return fmtHz (v[p]);
        case pMix:       return juce::String (juce::roundToInt (v[p])) + " %";
        case pLink: case pAir: case pEmphasis: return juce::String (juce::roundToInt (v[p])) + " %";
        case pGate:      return v[p] <= -79.5f ? juce::String ("Off") : fmtDb (v[p], false);
        case pZenerDrive: return juce::String (v[p], 1);
        case pThd:       return v[p] < 0.05f ? juce::String ("Off") : juce::String (v[p], 1);
        case pLimLevel:  return "+" + juce::String (v[p], 1) + " dBu";
        case pOptThr:    return v[p] < 0.5f ? juce::String ("Off") : juce::String (v[p], 1);
        default:         return fmtDb (v[p]);
    }
}

bool SimpleView::zoneLit (const Zone& z) const
{
    switch (z.action)
    {
        case 1: return (int) model == (int) z.value;
        case 2: return ! proc.graphView;
        case 3: return proc.graphView;
        case 4: return proc.scView;
        case 5: return ! proc.scView;
        default: break;
    }
    const float v = proc.value (z.param);
    if (z.toggle) return v >= 0.5f;
    return std::lround (v) == std::lround (z.value);
}

// ================= Souris =================

void SimpleView::mouseDown (const juce::MouseEvent& ev)
{
    const auto p = ev.position;
    for (const auto& z : zones)
    {
        if (! z.r.contains (p)) continue;
        switch (z.action)
        {
            case 1: proc.setModel ((Model) (int) z.value); break;
            case 2: proc.graphView = false; break;
            case 3: proc.graphView = true; break;
            case 4: proc.scView = true; rebuild(); break;
            case 5: proc.scView = false; rebuild(); break;
            case 6:
            {
                Values v = proc.values();
                applyTimeConst (v, (int) z.value);
                for (int q : { (int) pTimeConst, (int) pAttack, (int) pRelease, (int) pAutoRelease }) proc.setValue (q, v[q]);
                break;
            }
            default:
                if (z.toggle) proc.setValue (z.param, proc.value (z.param) >= 0.5f ? 0.0f : 1.0f);
                else proc.setValue (z.param, z.value);
                break;
        }
        repaint();
        return;
    }
}

void SimpleView::mouseMove (const juce::MouseEvent& ev)
{
    int h = -1;
    for (size_t i = 0; i < zones.size(); ++i)
        if (zones[i].r.contains (ev.position)) h = (int) i;
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void SimpleView::mouseExit (const juce::MouseEvent&)
{
    if (hover != -1) { hover = -1; repaint(); }
}

// ================= Mesures =================

void SimpleView::timerCallback()
{
    auto follow = [] (float& cur, float target, float fall)
    {
        cur = target > cur ? target : juce::jmax (target, cur - fall);
    };
    const float trim = proc.value (pTrimIn);
    for (int c = 0; c < 2; ++c)
    {
        follow (inLvl[c], proc.inDb[c].load() + trim, 1.5f);
        follow (outLvl[c], proc.outDb[c].load(), 1.5f);
    }
    const float gr = juce::jmin (proc.grDb[0].load(), proc.grDb[1].load());
    grLvl += 0.35f * (gr - grLvl);
    limLvl += 0.35f * (proc.limGrDb.load() - limLvl);
    const Eff e = interpret (model, proc.values());
    const float in = juce::jmax (proc.inDb[0].load(), proc.inDb[1].load()) + trim + e.inputDb;
    dotIn += 0.4f * (in - dotIn);
    dotGr += 0.4f * (gr - dotGr);
    repaint();
}

// ================= Dessin =================

static void button (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, bool lit, bool hover, float fontH = 12.0f)
{
    g.setColour (lit ? col::btnOn : (hover ? col::btnOff.brighter (0.4f) : col::btnOff));
    g.fillRoundedRectangle (r, 3.5f);
    g.setColour (lit ? col::btnOn.darker (0.45f) : col::line);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.5f, 1.0f);
    g.setColour (col::text);
    g.setFont (look::font (fontH, lit ? 700 : 600));
    g.drawFittedText (t, r.reduced (3, 0).toNearestInt(), juce::Justification::centred, 1, 0.75f);
}

void SimpleView::paintLevel (juce::Graphics& g, juce::Rectangle<float> r, const float* lvl)
{
    // échelle −60 … +6 dB
    auto yOf = [&] (float db) { return r.getBottom() - (juce::jlimit (-60.0f, 6.0f, db) + 60.0f) / 66.0f * r.getHeight(); };
    g.setFont (look::font (10.0f, 500));
    for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f, -60.0f })
    {
        const float y = yOf (db);
        g.setColour (col::dim);
        g.drawText (db > 0 ? "+" + juce::String ((int) db) : juce::String ((int) db), rf (r.getX() - 34, y - 6, 28, 12), juce::Justification::centredRight);
        g.setColour (col::line);
        g.drawHorizontalLine ((int) y, r.getX() - 4, r.getX());
    }
    const float bw = (r.getWidth() - 4) / 2;
    for (int c = 0; c < 2; ++c)
    {
        const auto b = rf (r.getX() + (float) c * (bw + 4), r.getY(), bw, r.getHeight());
        g.setColour (col::screen);
        g.fillRect (b);
        const float top = yOf (lvl[c]);
        juce::ColourGradient grad (juce::Colour (0xffe03a24), 0, yOf (0), juce::Colour (0xff5fc24a), 0, yOf (-60), false);
        grad.addColour (juce::jlimit (0.0, 1.0, (double) ((yOf (-6) - yOf (0)) / (yOf (-60) - yOf (0)))), juce::Colour (0xffe8c53a));
        g.setGradientFill (grad);
        g.fillRect (b.withTop (top));
    }
}

void SimpleView::paintVu (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (col::vuFace);
    g.fillRect (r);
    const juce::Point<float> pivot (r.getCentreX(), r.getBottom() + 70);
    const float R = r.getHeight() + 52, aMax = 0.8f;
    auto angle = [&] (float gr) { return -aMax + 2 * aMax * vuPos (gr); };

    juce::Path arc;
    arc.addCentredArc (pivot.x, pivot.y, R - 26, R - 26, 0, angle (-50), angle (0), true);
    g.setColour (col::vuInk);
    g.strokePath (arc, juce::PathStrokeType (1.2f));
    juce::Path redArc;
    redArc.addCentredArc (pivot.x, pivot.y, R - 24, R - 24, 0, angle (-1.5f), angle (0), true);
    g.setColour (col::red);
    g.strokePath (redArc, juce::PathStrokeType (3.0f));

    g.setFont (look::font (13.0f, 600));
    for (float db : { -50.0f, -30.0f, -20.0f, -10.0f, -5.0f, -3.0f, -1.0f, 0.0f })
    {
        const float a = angle (db);
        g.setColour (col::vuInk);
        g.drawLine ({ pivot.getPointOnCircumference (R - 26, a), pivot.getPointOnCircumference (R - 18, a) }, 1.3f);
        if (db == -3.0f || db == -1.0f) continue;
        const auto t = pivot.getPointOnCircumference (R - 8, a);
        g.drawText (juce::String ((int) db), rf (t.x - 16, t.y - 8, 32, 14), juce::Justification::centred);
    }
    for (float db : { -40.0f, -15.0f, -7.0f, -4.0f, -2.0f })
    {
        const float a = angle (db);
        g.drawLine ({ pivot.getPointOnCircumference (R - 26, a), pivot.getPointOnCircumference (R - 21, a) }, 0.9f);
    }
    g.setColour (col::vuInk.withAlpha (0.55f));
    g.setFont (look::font (11.0f, 600));
    g.drawText ("GAIN REDUCTION  dB", r.withTrimmedBottom (8).removeFromBottom (16).withTrimmedLeft (r.getWidth() * 0.55f), juce::Justification::centredLeft);

    // aiguille
    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (r.toNearestInt());
    const float a = angle (grLvl);
    g.setColour (juce::Colour (0xff141414));
    g.drawLine ({ pivot.getPointOnCircumference (R - 70, a), pivot.getPointOnCircumference (R - 14, a) }, 1.6f);

    // réduction du limiteur
    if (proc.value (pLimOn) >= 0.5f)
    {
        g.setColour (limLvl < -0.1f ? col::red : col::vuInk.withAlpha (0.45f));
        g.setFont (look::font (10.5f, 700));
        g.drawText ("LIMIT " + juce::String (limLvl, 1), r.reduced (6, 4), juce::Justification::topRight);
    }
}

void SimpleView::paintGraph (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (col::screen);
    g.fillRect (r);
    const auto a = r.reduced (24, 10).withTrimmedRight (-14);
    auto X = [&] (float db) { return a.getX() + (db - graphLo) / (graphHi - graphLo) * a.getWidth(); };
    auto Y = [&] (float db) { return a.getBottom() - (juce::jlimit (graphLo, graphHi, db) - graphLo) / (graphHi - graphLo) * a.getHeight(); };

    g.setFont (look::font (9.5f, 500));
    for (float db = graphLo; db <= graphHi; db += 12.0f)
    {
        g.setColour (juce::Colour (0xff34383c));
        g.drawVerticalLine ((int) X (db), a.getY(), a.getBottom());
        g.drawHorizontalLine ((int) Y (db), a.getX(), a.getRight());
        g.setColour (juce::Colour (0xff7d8287));
        g.drawText (juce::String ((int) db), rf (a.getX() - 24, Y (db) - 6, 20, 12), juce::Justification::centredRight);
    }
    g.setColour (juce::Colour (0xff4a4f54));
    g.drawLine (X (graphLo), Y (graphLo), X (graphHi), Y (graphHi), 1.0f);   // 1 : 1

    Engine tmp;
    tmp.setParams (interpret (model, proc.values()));
    juce::Path curve;
    for (float db = graphLo; db <= graphHi + 0.01f; db += 0.5f)
    {
        const float o = db + tmp.staticGain (db);
        if (db == graphLo) curve.startNewSubPath (X (db), Y (o));
        else curve.lineTo (X (db), Y (o));
    }
    g.setColour (col::amber);
    g.strokePath (curve, juce::PathStrokeType (2.0f));

    if (dotIn > graphLo)
    {
        const float x = X (juce::jmin (dotIn, graphHi)), y = Y (dotIn + dotGr);
        g.setColour (juce::Colours::white);
        g.fillEllipse (x - 4, y - 4, 8, 8);
    }
}

void SimpleView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (col::bgTop, 0, 0, col::bgBottom, 0, b.getHeight(), false));
    g.fillRect (b);

    // cadres
    g.setColour (col::line);
    g.drawRect (rf (6, 72, 1074, 380), 1.0f);
    g.drawVerticalLine (98, 72, 452);
    g.drawVerticalLine (770, 72, 452);
    g.drawVerticalLine (988, 72, 452);

    // bande des réglages propres
    g.setColour (col::strip);
    g.fillRect (rf (0, 456, b.getWidth(), b.getHeight() - 456));
    g.setColour (col::lineDark);
    g.drawHorizontalLine (456, 0, b.getWidth());
    g.setColour (col::text);
    g.setFont (look::font (13.0f, 700));
    g.drawText (juce::String::fromUTF8 (info (model).name).toUpperCase(), rf (16, 470, 190, 18), juce::Justification::left);
    g.setColour (col::label);
    g.setFont (look::font (11.0f, 500));
    g.drawText (juce::String::fromUTF8 (info (model).subtitle), rf (16, 488, 190, 16), juce::Justification::left);
    const bool hasOwn = std::any_of (zones.begin(), zones.end(), [] (const Zone& z) { return z.r.getY() > 456; })
                     || std::any_of (knobs.begin(), knobs.end(), [] (const Knob& k) { return k.s->getY() > 456; });
    if (! hasOwn)
    {
        g.setColour (col::dim);
        g.setFont (look::font (12.0f, 500));
        g.drawText (juce::String::fromUTF8 ("Pas de réglage propre à ce modèle : tout se règle au-dessus."),
                    rf (214, 486, 600, 18), juce::Justification::left);
    }

    // mesures d'entrée et de sortie
    paintLevel (g, rf (48, 104, 30, 256), inLvl);
    paintLevel (g, rf (1030, 104, 30, 256), outLvl);

    // affichage central
    const auto disp = rf (250, 108, 360, 140);
    if (proc.graphView) paintGraph (g, disp);
    else paintVu (g, disp);
    g.setColour (col::lineDark);
    g.drawRect (disp.expanded (1), 1.5f);

    // légendes
    g.setColour (col::label);
    g.setFont (look::font (11.5f, 700));
    for (auto& [r, t] : captions) g.drawText (t, r, juce::Justification::centred);

    // libellés et valeurs des boutons rotatifs
    for (auto& k : knobs)
    {
        const auto kb = k.s->getBounds().toFloat();
        if (k.label.isNotEmpty())
        {
            g.setColour (col::label);
            g.setFont (look::font (11.5f, 700));
            g.drawText (k.label, rf (kb.getCentreX() - 60, kb.getY() - 15, 120, 14), juce::Justification::centred);
        }
        g.setColour (col::text);
        g.setFont (look::font (11.5f, 500));
        g.drawText (valueText (k.param), rf (kb.getCentreX() - 60, kb.getBottom() - 1, 120, 14), juce::Justification::centred);
    }

    // boutons
    for (size_t i = 0; i < zones.size(); ++i)
    {
        const auto& z = zones[i];
        const bool tab = z.action >= 1 && z.action <= 5;
        button (g, z.r, z.text, zoneLit (z), (int) i == hover, tab && z.action == 1 ? 12.5f : 11.5f);
    }
}

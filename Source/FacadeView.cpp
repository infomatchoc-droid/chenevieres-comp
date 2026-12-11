#include "FacadeView.h"
#include "SimpleView.h"
#include "Look.h"

using namespace comp;

namespace
{
namespace col
{
    const juce::Colour bg { 0xff121110 }, tab { 0xff1f1d1b }, tabLine { 0xff34302c };
    const juce::Colour cream { 0xffe9e0cc }, creamDim { 0xffa79f90 }, label { 0xffb9b0a0 };
    const juce::Colour amber { 0xffeea548 }, amberDark { 0xff8a5a1c };
    const juce::Colour track { 0xff3b3835 }, cap { 0xff1b1a19 }, ink { 0xff2a2620 };
    const juce::Colour strip { 0xff181716 }, stripTop { 0xff22201e }, screen { 0xff0d0e0f };
}

juce::Rectangle<float> rf (float x, float y, float w, float h) { return { x, y, w, h }; }

float rad (float deg) { return juce::degreesToRadians (deg); }

bool usesLink (Model m)
{
    return m == Model::A2500 || m == Model::BusCompG || m == Model::DB160X || m == Model::PressorX || m == Model::VariMuV;
}
} // namespace

FacadeView::FacadeView (CompProcessor& p) : proc (p)
{
    setModel (proc.model());
    startTimerHz (30);
}

FacadeView::~FacadeView() { stopTimer(); }

float FacadeView::vuAngle (float db) const
{
    const auto& d = vu.db;
    const auto& a = vu.deg;
    if (d.empty()) return 0.0f;
    const size_t n = d.size();
    if (db <= d[0]) return juce::jmax (vu.minDeg, a[0] - (d[0] - db) * 0.5f * (a[1] - a[0]) / (d[1] - d[0]));
    if (db >= d[n - 1]) return juce::jmin (vu.maxDeg, a[n - 1] + (db - d[n - 1]) * vu.degPerDbOver);
    for (size_t i = 0; i + 1 < n; ++i)
        if (db <= d[i + 1])
            return a[i] + (db - d[i]) / (d[i + 1] - d[i]) * (a[i + 1] - a[i]);
    return a[n - 1];
}

int FacadeView::faceHeight() const { return bg.isValid() ? juce::roundToInt ((float) bg.getHeight() * scale) : 896; }

juce::Point<float> FacadeView::img (float x, float y) const { return { x * scale, (float) tabsH + (y - imgY0) * scale }; }

void FacadeView::setModel (Model m)
{
    model = m;
    rebuild();
}

// ================= Construction =================

void FacadeView::rebuild()
{
    knobs.clear();
    knobs.reserve (32);   // buildFet76 garde des pointeurs vers les éléments
    buttons.clear();
    captions.clear();
    hoverKnob = hoverButton = dragKnob = -1;

    // onglets des 16 modèles, une rangée
    {
        const float w = (1078.0f - 15 * 3) / 16;
        for (int i = 0; i < numModels; ++i)
        {
            Button b { rf (4 + (float) i * (w + 3), 4, w, 22), -1, (float) i, false, juce::String::fromUTF8 (info ((Model) i).name) };
            b.action = 1;
            buttons.push_back (b);
        }
    }

    vu = {};
    faceTrims = false;
    faceInMeter = faceOutMeter = logoBox = {};
    leds.clear();
    meterScale.clear();
    meterSeg = 0;
    faceExtra = nullptr;
    tubes.clear();
    if (model == Model::FET76) buildFet76();
    if (model == Model::Opto2A) buildOpto2A();
    if (model == Model::Opto3A) buildOpto3A();
    if (model == Model::TubeOneB) buildTubeOneB();
    if (model == Model::BusCompG) buildBusCompG();
    if (model == Model::A2500) buildA2500();
    if (model == Model::DB160X) buildDB160X();
    if (model == Model::PressorX) buildPressorX();
    if (model == Model::Fair670) buildFair670();
    if (model == Model::VariMuV) buildVariMuV();
    if (model == Model::ShadowMaster) buildShadowMaster();
    if (model == Model::N3309) buildN3309();
    if (model == Model::ZenerX) buildZenerX();
    if (model == Model::ProCX) buildProCX();
    if (model == Model::RCRen) buildRCRen();
    if (model == Model::RCVox) buildRCVox();
    buildStrip ((float) (tabsH + faceHeight()));
    setSize (logicalWidth, preferredHeight());
    repaint();
}

void FacadeView::buildFet76()
{
    bg = look::image ("fet76_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 219.0f;

    auto fetKnob = [&] (int param, float x, float y, float rClick, float a0, float sweep, Style st,
                        std::function<float (float)> toVal, std::function<float (float)> toPos)
    {
        Knob k { param, img (x, y), S (rClick), a0, sweep, std::move (toVal), std::move (toPos), st };
        knobs.push_back (std::move (k));
        return &knobs.back();
    };

    // INPUT et OUTPUT : cadran 0…54 sur 324°, 6° par graduation, le 0 en bas.
    // INPUT pousse le signal dans le seuil (seuil = −position), OUTPUT : 30 = 0 dB.
    auto* in = fetKnob (pThreshold, 207, 466, 95, 180, 324, Style::FetBig,
                        [] (float p) { return -54.0f * p; }, [] (float v) { return -v / 54.0f; });
    auto* out = fetKnob (pOutput, 1055, 466, 95, 180, 324, Style::FetBig,
                         [] (float p) { return 54.0f * p - 30.0f; }, [] (float v) { return (v + 30.0f) / 54.0f; });
    for (auto* k : { in, out }) { k->p0 = S (11); k->p1 = S (85); k->pw = S (7); }

    // ATTACK et RELEASE : comme sur l'original, vers la droite = plus rapide
    auto* att = fetKnob (pAttack, 654, 797, 58, 225, 270, Style::FetSmall,
                         [] (float p) { return 0.8f * std::pow (0.025f, p); },
                         [] (float v) { return std::log (juce::jmax (0.02f, v) / 0.8f) / std::log (0.025f); });
    auto* rel = fetKnob (pRelease, 870, 797, 58, 225, 270, Style::FetSmall,
                         [] (float p) { return 1100.0f * std::pow (50.0f / 1100.0f, p); },
                         [] (float v) { return std::log (juce::jmax (50.0f, v) / 1100.0f) / std::log (50.0f / 1100.0f); });
    for (auto* k : { att, rel }) { k->p0 = S (13); k->p1 = S (50); k->pw = S (6); }

    auto* knee = fetKnob (pKnee, 128, 1086, 50, 225, 270, Style::FetRing,
                          [] (float p) { return 24.0f * p; }, [] (float v) { return v / 24.0f; });
    knee->p0 = S (19); knee->p1 = S (36); knee->pw = S (5); knee->ringR = S (43);
    knee->valueBox = juce::Rectangle<float>::leftTopRightBottom (img (60, 1146).x, img (60, 1146).y, img (196, 1182).x, img (196, 1182).y);

    auto* mix = fetKnob (pMix, 843, 1085, 60, 225, 270, Style::FetRing,
                         [] (float p) { return 100.0f * p; }, [] (float v) { return v / 100.0f; });
    mix->p0 = S (18); mix->p1 = S (44); mix->pw = S (6); mix->ringR = S (55);
    mix->valueBox = juce::Rectangle<float>::leftTopRightBottom (img (775, 1146).x, img (775, 1146).y, img (911, 1182).x, img (911, 1182).y);

    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };

    // RATIO : une touche enfoncée à la fois, toutes allumées en « all buttons »
    const float rx[4][2] { { 107.5f, 197.5f }, { 210, 301 }, { 313.5f, 404 }, { 416, 507.5f } };
    const char* rt[4] { "4:1", "8:1", "12:1", "20:1" };
    const float rv[4] { 4, 8, 12, 20 };
    for (int i = 0; i < 4; ++i)
    {
        Button b { rect (rx[i][0], 762.5f, rx[i][1], 824), pRatio, rv[i], false, rt[i] };
        b.action = 4; b.spriteOff = "fet76_btn_ratio_off.png"; b.spriteOn = "fet76_btn_ratio_on.png";
        buttons.push_back (b);
    }
    // METER : ce que montre le vu-mètre
    const float my[3][2] { { 714, 762.5f }, { 774, 820 }, { 834, 881 } };
    const char* mt[3] { "GR", "IN", "OUT" };
    for (int i = 0; i < 3; ++i)
    {
        Button b { rect (1051, my[i][0], 1167.5f, my[i][1]), -1, (float) i, false, mt[i] };
        b.action = 2; b.spriteOff = "fet76_btn_meter_off.png"; b.spriteOn = "fet76_btn_meter_on.png";
        buttons.push_back (b);
    }
    {
        Button b { rect (512, 1062, 647, 1115), pAutoGain, 1, true, "ON" };
        b.spriteOff = "fet76_btn_on_off.png"; b.spriteOn = "fet76_btn_on_on.png";
        buttons.push_back (b);
        Button a { rect (1051.5f, 1057.5f, 1191.5f, 1110), pFetAll, 1, true, "ON" };
        a.spriteOff = b.spriteOff; a.spriteOn = b.spriteOn;
        buttons.push_back (a);
    }
    vu.db = { -30, -20, -10, -7, -5, -3, -1, 0 };
    vu.deg = { -57.8f, -42.8f, -23.6f, -2.1f, 14.2f, 31.8f, 46.1f, 57.9f };
    vu.pivot = img (625, 532);
    vu.r0 = S (44); vu.r1 = S (162); vu.w = S (3.2f);
    vu.minDeg = -62; vu.maxDeg = 66; vu.degPerDbOver = 11.8f;
    vu.limText = rect (692, 331, 810, 351);

    // l'emplacement libéré par MAKE UP (OUTPUT fait le même travail) : le médaillon de Pistache
    logoBox = rect (290, 1000, 404, 1114);
}

void FacadeView::buildOpto2A()
{
    bg = look::image ("opto2a_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 215.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, float rClick, Style st, std::function<float (float)> toVal, std::function<float (float)> toPos)
    {
        knobs.push_back ({ param, img (x, y), S (rClick), 225, 270, std::move (toVal), std::move (toPos), st });
        return &knobs.back();
    };

    // GAIN : 0…100, 50 = 0 dB, 0,8 dB par graduation ; PEAK REDUCTION : 0…100 -> seuil 0 à −60 dB
    auto* gain = add (pOutput, 395, 776, 106, Style::FetBig,
                      [] (float p) { return 80.0f * p - 40.0f; }, [] (float v) { return (v + 40.0f) / 80.0f; });
    auto* peak = add (pThreshold, 860, 776, 106, Style::FetBig,
                      [] (float p) { return -60.0f * p; }, [] (float v) { return -v / 60.0f; });
    for (auto* k : { gain, peak }) { k->p0 = S (25); k->p1 = S (98); k->pw = S (9); }

    // gains d'entrée et de sortie, dans les colonnes de mesure
    faceTrims = true;
    for (auto [param, x] : { std::pair<int, float> { pTrimIn, 68 }, { pTrimOut, 1190 } })
    {
        auto* pr = proc.param (param);
        auto* k = add (param, x, 846, 40, Style::FetRing,
                       [pr] (float p) { return pr->convertFrom0to1 (p); }, [pr] (float v) { return pr->convertTo0to1 (v); });
        k->p0 = S (8); k->p1 = S (29); k->pw = S (5); k->ringR = S (31);
        k->valueBox = x < 600 ? rect (30, 884, 108, 915) : rect (1151, 884, 1229, 915);
    }
    faceInMeter = rect (70, 322, 105, 783);
    faceOutMeter = rect (1188, 322, 1223, 783);
    for (auto [db, y] : { std::pair<float, float> { 6, 322 }, { 0, 376 }, { -6, 427 }, { -12, 477 }, { -18, 527 },
                          { -24, 576 }, { -36, 652 }, { -48, 723 }, { -60, 783 } })
        meterScale.push_back ({ db, img (0, y).y });

    // COMPRESS / LIMIT et EMPHASIS : inverseurs (deux images par inverseur)
    {
        Button b { rect (386, 972, 486, 1072), pLimit, 1, true, "" };
        b.spriteOff = "opto2a_tog_lim_a.png"; b.spriteOn = "opto2a_tog_lim_b.png";
        buttons.push_back (b);
        Button c { rect (264, 1000, 380, 1044), pLimit, 0, false, "" }; c.invisible = true; buttons.push_back (c);  // « COMPRESS »
        Button d { rect (492, 1000, 572, 1044), pLimit, 1, false, "" }; d.invisible = true; buttons.push_back (d);  // « LIMIT »
        Button e { rect (780, 979, 868, 1067), pEmphasis, 1, false, "" };
        e.action = 7; e.spriteOff = "opto2a_tog_emph_b.png"; e.spriteOn = "opto2a_tog_emph_a.png";
        buttons.push_back (e);
        Button f { rect (874, 1000, 1000, 1044), pEmphasis, 1, false, "" }; f.action = 7; f.invisible = true; buttons.push_back (f);
    }
    leds.push_back ({ rect (757, 1009, 781, 1033), [this] { return proc.value (pEmphasis) > 0.5f ? 1.0f : 0.0f; } });
    tubes.push_back (img (235, 462));

    // vu-mètre : cercle de l'échelle relevé sur l'image (centre 633,1 ; 762,3)
    vu.db = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
    vu.deg = { -32.2f, -23.2f, -15.6f, -8.5f, -0.6f, 4.6f, 10.0f, 15.7f, 22.0f, 28.3f, 34.8f };
    vu.pivot = img (633.1f, 762.3f);
    vu.r0 = S (190); vu.r1 = S (336); vu.w = S (4.5f);
    vu.minDeg = -37; vu.maxDeg = 38; vu.degPerDbOver = 6.3f;
    vu.clip.addRoundedRectangle (rect (402, 378, 858, 567), S (38));
    vu.modeText = rect (668, 527, 830, 552);
    vu.limText = rect (430, 527, 590, 552);
    vu.cyclesModes = true;
    {
        Button v { rect (402, 378, 858, 567), -1, 0, false, "" }; v.action = 6; v.invisible = true;
        buttons.push_back (v);
    }
}

void FacadeView::buildOpto3A()
{
    bg = look::image ("opto3a_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 112.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, float rClick, float a0, float sweep, Style st,
                    std::function<float (float)> toVal, std::function<float (float)> toPos)
    {
        knobs.push_back ({ param, img (x, y), S (rClick), a0, sweep, std::move (toVal), std::move (toPos), st });
        return &knobs.back();
    };
    auto logMap = [] (float lo, float hi)
    {
        return std::pair<std::function<float (float)>, std::function<float (float)>> {
            [lo, hi] (float p) { return lo * std::pow (hi / lo, p); },
            [lo, hi] (float v) { return std::log (juce::jlimit (lo, hi, v) / lo) / std::log (hi / lo); } };
    };

    // GAIN : −20 à +20 dB ; PEAK REDUCTION : 0…100 -> seuil 0 à −60 dB ; MIX : 0 à 100 %
    auto* gain = add (pOutput, 262, 733, 96, 229, 262, Style::FetBig,
                      [] (float p) { return 40.0f * p - 20.0f; }, [] (float v) { return (v + 20.0f) / 40.0f; });
    auto* peak = add (pThreshold, 628, 735, 98, 225, 270, Style::FetBig,
                      [] (float p) { return -60.0f * p; }, [] (float v) { return -v / 60.0f; });
    auto* mix = add (pMix, 1002, 728, 90, 225, 270, Style::FetBig,
                     [] (float p) { return 100.0f * p; }, [] (float v) { return v / 100.0f; });
    gain->p0 = S (14); gain->p1 = S (80);
    peak->p0 = S (14); peak->p1 = S (84);
    mix->p0 = S (14); mix->p1 = S (74);
    for (auto* k : { gain, peak, mix }) k->pw = S (9);

    // ATTACK, RELEASE, RATIO (échelles logarithmiques)
    auto [aTo, aFrom] = logMap (0.5f, 10.0f);
    auto [rTo, rFrom] = logMap (0.5f, 5.0f);
    auto [qTo, qFrom] = logMap (3.0f, 40.0f);
    auto* att = add (pOptAttack, 429, 1068, 52, 225, 270, Style::FetSmall, aTo, aFrom);
    auto* rel = add (pOptRelease, 663, 1063, 52, 225, 270, Style::FetSmall, rTo, rFrom);
    auto* rat = add (pOptRatio, 885, 1065, 52, 225, 270, Style::FetSmall, qTo, qFrom);
    for (auto* k : { att, rel, rat }) { k->p0 = S (8); k->p1 = S (44); k->pw = S (6); }

    // COMP / LIMIT : levier en haut ou en bas
    {
        Button b { rect (171, 1046, 245, 1120), pLimit, 1, true, "" };
        b.spriteOff = "opto3a_tog_comp_a.png"; b.spriteOn = "opto3a_tog_comp_b.png";
        buttons.push_back (b);
        Button c { rect (170, 998, 246, 1030), pLimit, 0, false, "" }; c.invisible = true; buttons.push_back (c);
        Button d { rect (170, 1134, 246, 1164), pLimit, 1, false, "" }; d.invisible = true; buttons.push_back (d);
    }
    // EMPHASIS : levier penché vers OFF ou vers ON
    {
        Button e { rect (1073, 1036, 1173, 1136), pEmphasis, 1, false, "" };
        e.action = 7; e.spriteOff = "opto3a_tog_emph_b.png"; e.spriteOn = "opto3a_tog_emph_a.png";
        buttons.push_back (e);
        Button f { rect (1070, 1000, 1180, 1030), pEmphasis, 1, false, "" }; f.action = 7; f.invisible = true; buttons.push_back (f);
        Button g2 { rect (1070, 1130, 1180, 1158), pEmphasis, 1, false, "" }; g2.action = 7; g2.invisible = true; buttons.push_back (g2);
    }
    // voyant : s'allume avec la réduction de gain
    leds.push_back ({ rect (68, 1061, 112, 1105), [this] { return juce::jlimit (0.0f, 1.0f, -grLvl / 8.0f); }, false });
    tubes.push_back (img (207, 388));

    // vu-mètre : cercle de l'échelle relevé sur l'image (centre 629,2 ; 647,3)
    vu.db = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
    vu.deg = { -29.8f, -21.0f, -14.9f, -9.3f, -1.1f, 3.4f, 7.8f, 13.4f, 19.2f, 25.8f, 31.4f };
    vu.pivot = img (629.2f, 647.3f);
    vu.r0 = S (205); vu.r1 = S (380); vu.w = S (3.6f);
    vu.minDeg = -34; vu.maxDeg = 35; vu.degPerDbOver = 5.6f;
    vu.clip.addRoundedRectangle (rect (386, 243, 872, 433), S (26));
    vu.modeText = rect (690, 398, 852, 424);
    vu.limText = rect (404, 398, 560, 424);
    vu.cyclesModes = true;
    {
        Button v { rect (386, 243, 872, 433), -1, 0, false, "" }; v.action = 6; v.invisible = true;
        buttons.push_back (v);
    }
}

// bouton dont les graduations ne sont pas régulières : (valeur, angle) relevés sur l'image, interpolés en log ou en linéaire
static std::pair<std::function<float (float)>, std::function<float (float)>> tableMap (std::vector<float> val, std::vector<float> deg, bool logScale)
{
    auto f = [logScale] (float v) { return logScale ? std::log (v) : v; };
    auto fi = [logScale] (float v) { return logScale ? std::exp (v) : v; };
    const float a0 = deg.front(), sw = deg.back() - deg.front();
    auto toVal = [=] (float p)
    {
        const float a = a0 + p * sw;
        for (size_t i = 0; i + 1 < deg.size(); ++i)
            if (a <= deg[i + 1] || i + 2 == deg.size())
                return fi (f (val[i]) + (a - deg[i]) / (deg[i + 1] - deg[i]) * (f (val[i + 1]) - f (val[i])));
        return val.back();
    };
    auto toPos = [=] (float v)
    {
        v = juce::jlimit (val.front(), val.back(), v);
        for (size_t i = 0; i + 1 < val.size(); ++i)
            if (v <= val[i + 1] || i + 2 == val.size())
                return (deg[i] + (f (v) - f (val[i])) / (f (val[i + 1]) - f (val[i])) * (deg[i + 1] - deg[i]) - a0) / sw;
        return 1.0f;
    };
    return { toVal, toPos };
}

void FacadeView::buildTubeOneB()
{
    bg = look::image ("tube1b_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 222.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, float ringR, float a0, float sweep,
                    std::function<float (float)> toVal, std::function<float (float)> toPos, float bx, float by, bool big)
    {
        Knob k { param, img (x, y), S (ringR + 12), a0, sweep, std::move (toVal), std::move (toPos), Style::FetRing };
        k.ringR = S (ringR);
        k.p0 = S (big ? 22 : 19); k.p1 = S (big ? 59 : 54); k.pw = S (7);
        k.valueBox = rect (bx + 6, by + 5, bx + 119, by + 36);
        k.amber = true;
        knobs.push_back (std::move (k));
        return &knobs.back();
    };

    // rangée du haut : graduations relevées sur la façade
    add (pThreshold, 174.5f, 739.4f, 70.8f, 243, 236,
         [] (float p) { return -40.0f + 40.0f * p; }, [] (float v) { return (v + 40.0f) / 40.0f; }, 113, 865, true);
    {
        auto [tv, tp] = tableMap ({ 1.5f, 4, 6, 10 }, { 247, 335, 382, 459 }, true);
        add (pRatio, 436.6f, 738.1f, 66.8f, 247, 212, tv, tp, 375, 865, true);
    }
    {
        auto [tv, tp] = tableMap ({ 0.3f, 1, 3, 10, 30 }, { 249, 347, 381, 429, 475 }, true);
        add (pAttack, 820.6f, 741.1f, 67.2f, 249, 226, tv, tp, 758, 865, true);
    }
    {
        // RELEASE : 0,1 à 2,5 s, puis AUTO (= Fix/Man : release rapide fixe + release lent réglé)
        auto [tv, tp] = tableMap ({ 100, 300, 600, 1200, 2500 }, { 244, 313, 358, 405, 449 }, true);
        auto* rel = add (pRelease, 1075.6f, 739.5f, 69.4f, 244, 231, tv, tp, 1017, 865, true);
        const float autoPos = (462.0f - 244.0f) / 231.0f, relMax = (449.0f - 244.0f) / 231.0f;
        rel->customPos = [this, tp = tp] { return proc.value (pArSelect) > 1.5f ? 1.0f : tp (proc.value (pRelease)) * (205.0f / 231.0f); };
        rel->customSet = [this, tv = tv, autoPos, relMax] (float p)
        {
            if (p >= autoPos) { proc.setValue (pArSelect, 2.0f); return; }
            if (proc.value (pArSelect) > 1.5f) proc.setValue (pArSelect, 1.0f);
            if (auto* pr = proc.param (pRelease))
                pr->setValueNotifyingHost (pr->convertTo0to1 (tv (juce::jmin (p, relMax) / (205.0f / 231.0f))));
        };
    }
    // rangée du bas
    add (pKnee, 196.7f, 1059.6f, 59.5f, 228, 265,
         [] (float p) { return 24.0f * (1.0f - p); }, [] (float v) { return 1.0f - v / 24.0f; }, 0, 0, false)->valueBox = {};
    add (pOutput, 481.3f, 1059.7f, 61.5f, 231, 262,
         [] (float p) { return 24.0f * p; }, [] (float v) { return v / 24.0f; }, 423, 1153, false);
    add (pScHpf, 768.9f, 1059.7f, 61.7f, 231, 262,
         [] (float p) { return p < 0.04f ? 0.0f : 20.0f * std::pow (20.0f, (p - 0.04f) / 0.96f); },
         [] (float v) { return v < 10.0f ? 0.0f : 0.04f + 0.96f * std::log (juce::jlimit (20.0f, 400.0f, v) / 20.0f) / std::log (20.0f); },
         709, 1153, false);
    add (pMix, 1060.5f, 1059.0f, 60.1f, 227, 266,
         [] (float p) { return 100.0f * p; }, [] (float v) { return v / 100.0f; }, 1003, 1153, false);

    // MODE : FIXED (levier en haut) / MANUAL ; les voyants suivent (les deux en Fix/Man)
    {
        Button b { rect (595, 738, 661, 804), pArSelect, 1, false, "" };
        b.action = 8; b.spriteOff = "tube1b_tog_a.png"; b.spriteOn = "tube1b_tog_b.png";
        buttons.push_back (b);
        Button f { rect (590, 678, 666, 732), pArSelect, 0, false, "" }; f.invisible = true; buttons.push_back (f);
        Button m { rect (586, 812, 670, 868), pArSelect, 1, false, "" }; m.invisible = true; buttons.push_back (m);
    }
    leds.push_back ({ rect (619, 710, 637, 728), [this] { return proc.value (pArSelect) < 0.5f ? 1.0f : 0.0f; } });
    leds.push_back ({ rect (619, 846, 637, 864), [this] { return proc.value (pArSelect) > 0.5f ? 1.0f : 0.0f; } });
    tubes.push_back (img (188, 500));
    tubes.push_back (img (1067, 500));

    // vu-mètre : cercle de l'échelle relevé sur l'image (centre 627,6 ; 849,0)
    vu.db = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
    vu.deg = { -25.4f, -18.2f, -12.0f, -7.0f, 0.1f, 3.9f, 8.1f, 13.4f, 18.4f, 23.3f, 27.8f };
    vu.pivot = img (627.6f, 849.0f);
    vu.r0 = S (296); vu.r1 = S (430); vu.w = S (4.2f);
    vu.minDeg = -29; vu.maxDeg = 31; vu.degPerDbOver = 4.5f;
    vu.clip.addRoundedRectangle (rect (378, 374, 880, 553), S (30));
    vu.modeText = rect (690, 505, 860, 530);
    vu.limText = rect (398, 505, 560, 530);
    vu.cyclesModes = true;
    {
        Button v { rect (378, 374, 880, 553), -1, 0, false, "" }; v.action = 6; v.invisible = true;
        buttons.push_back (v);
    }
}

void FacadeView::buildBusCompG()
{
    bg = look::image ("busg_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 232.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, float capR, std::function<float (float)> toVal, std::function<float (float)> toPos)
    {
        Knob k { param, img (x, y), S (capR + 18), 225, 270, std::move (toVal), std::move (toPos), Style::FetSmall };
        k.p0 = S (capR * 0.22f); k.p1 = S (capR - 1); k.pw = S (capR > 50 ? 7.5f : 6.0f);
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    // crans : la valeur la plus proche, à positions régulières
    auto steps = [] (std::vector<float> vals)
    {
        const float n = (float) (vals.size() - 1);
        return std::pair<std::function<float (float)>, std::function<float (float)>> {
            [vals, n] (float p) { return vals[(size_t) juce::jlimit (0, (int) n, juce::roundToInt (p * n))]; },
            [vals, n] (float v)
            {
                size_t best = 0;
                for (size_t i = 1; i < vals.size(); ++i)
                    if (std::abs (std::log (v / vals[i])) < std::abs (std::log (v / vals[best]))) best = i;
                return (float) best / n;
            } };
    };

    add (pThreshold, 266.5f, 801.5f, 58.3f, [] (float p) { return -30.0f + 30.0f * p; }, [] (float v) { return (v + 30.0f) / 30.0f; });
    { auto [tv, tp] = steps ({ 2, 4, 10 });                  add (pRatio, 503.5f, 799.5f, 60.0f, tv, tp); }
    { auto [tv, tp] = steps ({ 0.1f, 0.3f, 1, 3, 10, 30 }); add (pAttack, 749.5f, 801.5f, 58.2f, tv, tp); }
    {
        // RELEASE : 0,1 / 0,3 / 0,6 / 1,2 s, puis Auto
        auto* rel = add (pRelease, 1002.5f, 802.5f, 58.3f, [] (float) { return 0.0f; }, [] (float) { return 0.0f; });
        static const float rv[] { 100, 300, 600, 1200 };
        rel->customPos = [this]
        {
            if (proc.value (pAutoRelease) >= 0.5f) return 1.0f;
            const float v = proc.value (pRelease);
            int best = 0;
            for (int i = 1; i < 4; ++i) if (std::abs (std::log (v / rv[i])) < std::abs (std::log (v / rv[best]))) best = i;
            return (float) best / 4.0f;
        };
        rel->customSet = [this] (float p)
        {
            const int i = juce::jlimit (0, 4, juce::roundToInt (p * 4.0f));
            if (i == 4) { proc.setValue (pAutoRelease, 1.0f); return; }
            proc.setValue (pAutoRelease, 0.0f);
            if (auto* pr = proc.param (pRelease)) pr->setValueNotifyingHost (pr->convertTo0to1 (rv[i]));
        };
    }
    {
        // SC FILTER : 60 à 300 Hz ; la touche coupe le filtre en gardant la fréquence choisie
        auto* sc = add (pScHpf, 280.5f, 1024.5f, 38.0f, [] (float) { return 0.0f; }, [] (float) { return 0.0f; });
        sc->customPos = [this]
        {
            const float v = proc.value (pScHpf);
            return std::log (juce::jlimit (60.0f, 300.0f, v >= 10.0f ? v : scLastHz) / 60.0f) / std::log (5.0f);
        };
        sc->customSet = [this] (float p)
        {
            scLastHz = 60.0f * std::pow (5.0f, p);
            if (auto* pr = proc.param (pScHpf)) pr->setValueNotifyingHost (pr->convertTo0to1 (scLastHz));
        };
        Button b { rect (99, 1004, 188, 1050), pScHpf, 1, false, "OFF" };
        b.action = 9; b.spriteOff = "busg_btn_off.png"; b.spriteOn = "busg_btn_on.png";
        buttons.push_back (b);
    }
    add (pMix, 885.5f, 1022.5f, 40.9f, [] (float p) { return 100.0f * p; }, [] (float v) { return v / 100.0f; });
    add (pOutput, 1092.5f, 1022.5f, 41.3f, [] (float p) { return 24.0f * p; }, [] (float v) { return v / 24.0f; });

    // mesures à diodes (les gains d'entrée et de sortie restent dans le bandeau)
    faceInMeter = rect (127, 337, 173, 647);
    faceOutMeter = rect (1130, 337, 1176, 647);
    for (auto [db, y] : { std::pair<float, float> { 6, 337 }, { 0, 380 }, { -6, 415 }, { -12, 450 }, { -18, 486 },
                          { -24, 521 }, { -36, 575 }, { -48, 608 }, { -60, 647 } })
        meterScale.push_back ({ db, img (0, y).y });
    meterSeg = S (12.4f);

    // vu-mètre de compression : 0 à droite, −30 à gauche (relevé sur l'image, centre 639,2 ; 777,3)
    vu.db = { -30, -25, -20, -15, -10, -7.5f, -5, 0 };
    vu.deg = { -32.6f, -26.6f, -20.5f, -13.6f, -6.6f, 0.9f, 8.0f, 30.0f };
    vu.pivot = img (639.2f, 777.3f);
    vu.r0 = S (248); vu.r1 = S (418); vu.w = S (3.8f);
    vu.minDeg = -36; vu.maxDeg = 31; vu.degPerDbOver = 2.0f;
    vu.clip.addRoundedRectangle (rect (330, 300, 926, 528), S (6));
    vu.limText = rect (350, 498, 520, 522);
}

void FacadeView::buildA2500()
{
    bg = look::image ("a2500_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 222.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, float capR, float a0, float sweep, std::function<float (float)> toVal, std::function<float (float)> toPos)
    {
        Knob k { param, img (x, y), S (capR + 16), a0, sweep, std::move (toVal), std::move (toPos), Style::FetSmall };
        k.p0 = S (capR > 50 ? 8 : 3); k.p1 = S (capR - 3); k.pw = S (capR > 50 ? 7.5f : 5.5f);
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    auto steps = [] (std::vector<float> vals)
    {
        const float n = (float) (vals.size() - 1);
        return std::pair<std::function<float (float)>, std::function<float (float)>> {
            [vals, n] (float p) { return vals[(size_t) juce::jlimit (0, (int) n, juce::roundToInt (p * n))]; },
            [vals, n] (float v)
            {
                size_t best = 0;
                for (size_t i = 1; i < vals.size(); ++i)
                    if (std::abs (std::log (v / vals[i])) < std::abs (std::log (v / vals[best]))) best = i;
                return (float) best / n;
            } };
    };

    add (pThreshold, 373.5f, 693.5f, 67.6f, 239, 242, [] (float p) { return -30.0f + 30.0f * p; }, [] (float v) { return (v + 30.0f) / 30.0f; });
    { auto [tv, tp] = steps ({ 1.5f, 2, 3, 4, 6, 10 });                add (pRatio, 898.5f, 692.5f, 67.5f, 241, 237, tv, tp); }
    { auto [tv, tp] = steps ({ 0.03f, 0.1f, 0.3f, 1, 3, 10, 30 });    add (pAttack, 289.0f, 923.5f, 34.0f, 245, 230, tv, tp); }
    {
        // RELEASE : graduations du cadran (0,1 à 12 s) ; la course s'arrête à 5 s, le maximum du réglage
        auto [tv, tp] = tableMap ({ 100, 300, 600, 1000, 3000, 5000 }, { 246, 286, 320, 361, 401, 425.3f }, true);
        add (pRelease, 482.0f, 926.0f, 34.0f, 246, 179.3f, tv, tp);
    }
    // gains d'entrée et de sortie, dans les colonnes de mesure
    faceTrims = true;
    for (auto [param, x, bx] : { std::tuple<int, float, float> { pTrimIn, 96.5f, 66 }, { pTrimOut, 1150.5f, 1120 } })
    {
        auto* pr = proc.param (param);
        auto* k = add (param, x, 822.5f, 40, 225, 270,
                       [pr] (float p) { return pr->convertFrom0to1 (p); }, [pr] (float v) { return pr->convertTo0to1 (v); });
        k->p0 = S (4); k->p1 = S (34); k->pw = S (5.5f);
        k->valueBox = rect (bx, 881, bx + 69, 915);
    }
    faceInMeter = rect (93, 352, 142, 752);
    faceOutMeter = rect (1148, 352, 1197, 752);
    for (auto [db, y] : { std::pair<float, float> { 6, 352 }, { 0, 401 }, { -6, 447 }, { -12, 492 }, { -18, 538 },
                          { -24, 583 }, { -36, 651 }, { -48, 702 }, { -60, 752 } })
        meterScale.push_back ({ db, img (0, y).y });

    // touches : texte dessiné, images de touche éteinte / allumée
    auto key = [&] (float x0, float y0, float x1, float y1, int param, float value, const char* text, int action, bool toggle = false)
    {
        Button b { rect (x0, y0, x1, y1), param, value, toggle, text };
        b.action = action; b.spriteOff = "a2500_key_off.png"; b.spriteOn = "a2500_key_on.png";
        buttons.push_back (b);
    };
    key (536, 597.5f, 589, 647.5f, -1, 1, "IN", 2);
    key (600, 597.5f, 656, 649, -1, 0, "GR", 2);
    key (666, 597.5f, 720, 647.5f, -1, 2, "OUT", 2);
    key (559, 725, 621, 776, pKnee, 12, "SOFT", 10);
    key (634, 725, 697.5f, 776, pKnee, 0, "HARD", 10);
    key (606, 902.5f, 666, 955, pPunch, 0, "NORM", 0);
    key (675, 902.5f, 735, 955, pPunch, 2, "MED", 0);
    key (744, 902.5f, 804, 955, pPunch, 3, "LOUD", 0);
    key (845, 902.5f, 901, 955, pFeedback, 0, "NEW", 0);
    key (913, 902.5f, 973, 955, pFeedback, 1, "OLD", 0);
    key (981, 902.5f, 1041, 955, pLink, 100, "LINK", 11);

    logoBox = rect (234, 340, 330, 436);

    // vu-mètre : relevé sur l'image (centre 624,4 ; 696,3)
    vu.db = { -30, -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
    vu.deg = { -32.4f, -24.4f, -15.9f, -11.2f, -6.4f, 0.2f, 4.6f, 9.4f, 14.6f, 20.5f, 26.7f, 32.8f };
    vu.pivot = img (624.4f, 696.3f);
    vu.r0 = S (205); vu.r1 = S (344); vu.w = S (4.0f);
    vu.minDeg = -36; vu.maxDeg = 35; vu.degPerDbOver = 6.0f;
    vu.clip.addRoundedRectangle (rect (398, 296, 860, 498), S (30));
    vu.limText = rect (716, 466, 846, 490);
}

void FacadeView::buildDB160X()
{
    bg = look::image ("db160_bg.jpg");
    scale = (float) logicalWidth / 1685.0f;
    imgY0 = 212.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, float capR, bool big, float a0, float sweep,
                    std::function<float (float)> toVal, std::function<float (float)> toPos, juce::Rectangle<float> box)
    {
        Knob k { param, img (x, y), S (capR + 18), a0, sweep, std::move (toVal), std::move (toPos), Style::Silver };
        if (big) { k.p0 = S (capR * 0.44f); k.p1 = S (capR * 0.94f); k.t0 = S (capR + 7); k.t1 = S (capR + 17); k.pw = S (6); }
        else     { k.p0 = S (3); k.p1 = S (capR * 0.74f); k.pw = S (4.5f); }
        k.valueBox = box;
        k.whiteValue = true;
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    auto logMap = [] (float lo, float hi)
    {
        return std::pair<std::function<float (float)>, std::function<float (float)>> {
            [lo, hi] (float p) { return lo * std::pow (hi / lo, p); },
            [lo, hi] (float v) { return std::log (juce::jlimit (lo, hi, v) / lo) / std::log (hi / lo); } };
    };

    add (pThreshold, 340.5f, 398.5f, 51, true, 240, 240,
         [] (float p) { return -40.0f + 40.0f * p; }, [] (float v) { return (v + 40.0f) / 40.0f; }, rect (292, 492, 389, 520));
    {
        // COMPRESSION : 1:1 … 4:1 puis ∞ (25 sur le réglage) ; INFINITY+ au-delà, par sa touche
        auto [tv, tp] = tableMap ({ 1, 1.5f, 2, 3, 4, 25 }, { 240, 305, 360, 405, 442, 480 }, true);
        auto* r = add (pRatio, 607.5f, 402.5f, 48, true, 240, 240, tv, tp, rect (560, 492, 657, 520));
        r->customPos = [this, tp = tp] { return proc.value (pRatio) > 25.0f ? 1.0f : tp (proc.value (pRatio)); };
        r->customSet = [this, tv = tv] (float p) { if (auto* pr = proc.param (pRatio)) pr->setValueNotifyingHost (pr->convertTo0to1 (tv (p))); };
    }
    add (pOutput, 877.5f, 403.5f, 48, true, 240, 240,
         [] (float p) { return -20.0f + 40.0f * p; }, [] (float v) { return (v + 20.0f) / 40.0f; }, rect (830, 492, 927, 520));
    { auto [tv, tp] = logMap (0.1f, 200.0f);  add (pDbxAttack, 582.5f, 718.5f, 38, false, 240, 240, tv, tp, rect (539, 775, 625, 803)); }
    { auto [tv, tp] = logMap (10.0f, 3000.0f); add (pDbxRelease, 837.5f, 716.5f, 38, false, 240, 240, tv, tp, rect (796, 775, 880, 803)); }

    // gains d'entrée et de sortie, dans les colonnes de mesure
    faceTrims = true;
    for (auto [param, x] : { std::pair<int, float> { pTrimIn, 107.5f }, { pTrimOut, 1580.5f } })
    {
        auto* pr = proc.param (param);
        auto* k = add (param, x, 700.5f, 25, false, 225, 270,
                       [pr] (float p) { return pr->convertFrom0to1 (p); }, [pr] (float v) { return pr->convertTo0to1 (v); },
                       rect (x - 36, 742, x + 36, 769));
        k->p0 = S (6); k->p1 = S (19); k->t0 = S (22); k->t1 = S (31); k->pw = S (4.5f);
    }
    faceInMeter = rect (93, 271, 140, 647);
    faceOutMeter = rect (1566, 271, 1614, 647);
    for (auto [db, y] : { std::pair<float, float> { 6, 271 }, { 0, 304 }, { -6, 340 }, { -12, 372 }, { -18, 404 },
                          { -24, 442 }, { -36, 517 }, { -48, 587 }, { -60, 647 } })
        meterScale.push_back ({ db, img (0, y).y });

    // lampes du vu-mètre, MODE, INFINITY+
    auto lamp = [&] (float x0, float y0, float x1, float y1, int param, float value, int action)
    {
        Button b { rect (x0, y0, x1, y1), param, value, false, "" };
        b.action = action; b.spriteOff = "db160_lamp_off.png"; b.spriteOn = "db160_lamp_on.png";
        buttons.push_back (b);
    };
    lamp (1088, 573, 1167, 610, -1, 1, 2);
    lamp (1224, 572, 1302, 610, -1, 0, 2);
    lamp (1362, 573, 1440, 610, -1, 2, 2);
    lamp (1017, 705, 1088, 745, pRatio, 40, 13);
    for (auto [x0, x1, value, text] : { std::tuple<float, float, float, const char*> { 246, 330, 12, "COMP" }, { 334, 415, 0, "LIMIT" } })
    {
        Button b { rect (x0, 713, x1, 752), pKnee, value, false, text };
        b.action = 12; b.spriteOff = "db160_key_off.png"; b.spriteOn = "db160_key_on.png";
        buttons.push_back (b);
    }

    // vu-mètre : relevé sur l'image (centre 1251,8 ; 632,7) ; 0 VU = −18 dBFS en entrée / sortie
    vu.db = { -40, -30, -20, -10, 0, 10, 20 };
    vu.deg = { -29.6f, -20.2f, -10.8f, -0.1f, 10.2f, 19.6f, 29.3f };
    vu.pivot = img (1251.8f, 632.7f);
    vu.r0 = S (150); vu.r1 = S (290); vu.w = S (3.2f);
    vu.minDeg = -32; vu.maxDeg = 32; vu.degPerDbOver = 1.0f;
    vu.clip.addRoundedRectangle (rect (1050, 270, 1455, 490), S (14));
    vu.limText = rect (1070, 448, 1200, 474);

    // noms : le modèle à la place des logos de la maquette
    faceExtra = [this, rect] (juce::Graphics& g)
    {
        auto draw = [&] (juce::Rectangle<float> r, float h, juce::Colour first, juce::Colour second, juce::Justification j)
        {
            juce::AttributedString as;
            as.append ("DB-", look::font (h, 700), first);
            as.append ("160X", look::font (h, 700), second);
            as.setJustification (j);
            as.draw (g, r);
        };
        draw (rect (228, 556, 460, 622), S (66), juce::Colour (0xfff2f0ea), juce::Colour (0xffd8231c), juce::Justification::centredLeft);
        draw (rect (1256, 672, 1430, 734), S (54), juce::Colour (0xfff2f0ea), juce::Colour (0xfff2f0ea), juce::Justification::centredLeft);
        draw (rect (1180, 398, 1324, 446), S (40), juce::Colour (0xe0201c18), juce::Colour (0xe0201c18), juce::Justification::centred);
    };
}

void FacadeView::buildPressorX()
{
    bg = look::image ("pressor_bg.jpg");
    scale = (float) logicalWidth / 1685.0f;
    imgY0 = 220.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, std::vector<float> vals, std::vector<float> degs, bool logScale)
    {
        auto [tv, tp] = tableMap (vals, degs, logScale);
        Knob k { param, img (x, y), S (70), degs.front(), degs.back() - degs.front(), tv, tp, Style::Silver };
        k.p0 = S (9); k.p1 = S (50); k.pw = S (7);
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    const std::vector<float> dbSteps { -10, -6, -4, -2, 0, 2, 4, 6, 10 };
    const std::vector<float> dbDegs { 248.5f, 268, 300, 330, 360, 390, 420, 452, 471.5f };
    // INPUT pousse le signal vers le seuil (0 = −18 dB, le réglage d'usine) ; OUTPUT : gain de sortie
    {
        auto* in = add (pThreshold, 343.5f, 597.5f, dbSteps, dbDegs, false);
        auto [tv, tp] = tableMap (dbSteps, dbDegs, false);
        in->toVal = [tv = tv] (float p) { return -18.0f - tv (p); };
        in->toPos = [tp = tp] (float v) { return tp (-18.0f - v); };
    }
    add (pOutput, 1334.0f, 606.0f, dbSteps, dbDegs, false);
    add (pAttack, 662.5f, 606.0f, { 0.5f, 1, 2, 3, 5, 7, 10, 30, 50 }, { 230, 255, 282, 307.5f, 360, 387, 409, 432, 456 }, true);
    add (pRelease, 1001.0f, 606.0f, { 50, 100, 200, 300, 500, 1000, 2000, 3000, 3500 },
         { 243.4f, 268, 299, 327.4f, 358, 389.8f, 421.3f, 452, 459.5f }, true);

    // gains d'entrée et de sortie, dans les colonnes de mesure
    faceTrims = true;
    for (auto [param, x, y] : { std::tuple<int, float, float> { pTrimIn, 64.5f, 670.5f }, { pTrimOut, 1625.5f, 671.5f } })
    {
        auto* pr = proc.param (param);
        Knob k { param, img (x, y), S (40), 225, 270, [pr] (float p) { return pr->convertFrom0to1 (p); },
                 [pr] (float v) { return pr->convertTo0to1 (v); }, Style::FetSmall };
        k.p0 = S (4); k.p1 = S (27); k.pw = S (5);
        k.valueBox = rect (x - 34, 704, x + 34, 732);
        knobs.push_back (std::move (k));
    }
    faceInMeter = rect (56, 293, 103, 619);
    faceOutMeter = rect (1617, 293, 1664, 619);
    for (auto [db, y] : { std::pair<float, float> { 6, 293 }, { 0, 329 }, { -6, 368 }, { -12, 407 }, { -18, 446 },
                          { -24, 483 }, { -36, 535 }, { -48, 575 }, { -60, 619 } })
        meterScale.push_back ({ db, img (0, y).y });

    // touches carrées : image éteinte / allumée, libellés imprimés au-dessus
    auto btn = [&] (float x0, float y0, float x1, float y1, int param, float value, int action, bool toggle = false)
    {
        Button b { rect (x0, y0, x1, y1), param, value, toggle, "" };
        b.action = action; b.spriteOff = "pressor_btn_off.png"; b.spriteOn = "pressor_btn_on.png";
        buttons.push_back (b);
    };
    const float rx[8][2] { { 1095, 1140 }, { 1155, 1196 }, { 1205, 1246 }, { 1255, 1299 }, { 1305, 1345 }, { 1352.5f, 1392.5f }, { 1405, 1446 }, { 1456, 1496 } };
    const float rv[8] { 1, 2, 3, 4, 6, 10, 20, 30 };
    for (int i = 0; i < 8; ++i) btn (rx[i][0], 311, rx[i][1], 340, pRatio, rv[i], 14);
    btn (296, 407.5f, 349, 437.5f, pRatio, 10, 14);          // Opto = 10:1
    btn (371, 407.5f, 421, 437.5f, pRatio, 30, 14);          // Nuke
    btn (446, 407.5f, 495, 437.5f, pFetAll, 1, 0, true);     // British
    btn (520, 407.5f, 571, 437.5f, pDist2, 1, 0, true);
    btn (597.5f, 407.5f, 648.5f, 437.5f, pDist3, 1, 0, true);
    btn (766, 407.5f, 805, 437.5f, pDetector, 1, 15);        // HP SC
    btn (930, 407.5f, 983.5f, 437.5f, pPxPeak, 0, 0);        // RMS
    btn (1010, 407.5f, 1061, 437.5f, pPxPeak, 1, 0);         // Peak
    btn (1152.5f, 407.5f, 1188.5f, 435, pLink, 100, 11);     // LINK
    const float sx[4][2] { { 1287.5f, 1320 }, { 1339, 1371 }, { 1390, 1425 }, { 1442.5f, 1475 } };
    for (int i = 0; i < 4; ++i) btn (sx[i][0], 425, sx[i][1], 447.5f, pThd, (float) i * 10.0f / 3.0f, 16);

    // diodes de réduction de gain : 40 … 1 dB
    const float ledDb[11] { 40, 30, 20, 15, 10, 8, 6, 4, 3, 2, 1 };
    const float ledX[11] { 625, 664, 702.5f, 742.5f, 781, 820, 859, 898, 938, 977.5f, 1015 };
    const juce::uint32 ledCol[11] { 0xffe8231c, 0xffe8231c, 0xffe8231c, 0xffe8231c, 0xffff7a10, 0xffffb21c, 0xffffc81c,
                                    0xfff2e01c, 0xffd8ea1c, 0xff8ee81c, 0xff3ce81c };
    for (int i = 0; i < 11; ++i)
    {
        const float th = ledDb[i];
        Led l { rect (ledX[i] - 9, 316, ledX[i] + 9, 334), [this, th] { return juce::jlimit (0.0f, 1.0f, (-grLvl - th) / (0.25f * th) + 1.0f); }, false };
        l.colour = juce::Colour (ledCol[i]);
        leds.push_back (l);
    }
}

void FacadeView::buildFair670()
{
    bg = look::image ("fair_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 172.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, float R, float a0, float sweep, std::function<float (float)> toVal, std::function<float (float)> toPos)
    {
        Knob k { param, img (x, y), S (R + 10), a0, sweep, std::move (toVal), std::move (toPos), Style::FetBig };
        k.p0 = S (10); k.p1 = S (R > 70 ? 54 : 50); k.pw = S (8);
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    // INPUT / OUTPUT : −24 à +4 dB ; THRESHOLD : −30 à 0 dB
    add (pInput, 193.5f, 503.5f, 77, 250.5f, 222, [] (float p) { return -24.0f + 28.0f * p; }, [] (float v) { return (v + 24.0f) / 28.0f; });
    add (pOutput, 1065.5f, 504.5f, 78, 250.5f, 222, [] (float p) { return -24.0f + 28.0f * p; }, [] (float v) { return (v + 24.0f) / 28.0f; });
    add (pThreshold, 240.5f, 780.5f, 65, 299.2f, 120, [] (float p) { return -30.0f + 30.0f * p; }, [] (float v) { return (v + 30.0f) / 30.0f; });
    {
        auto [tv, tp] = tableMap ({ 2, 4, 6, 10, 20, 30 }, { 335.7f, 388, 421.6f, 456.2f, 483.8f, 529.3f }, true);
        add (pFairRatio, 492.5f, 777.5f, 64, 335.7f, 193.6f, tv, tp);
    }
    // ATTACK et RELEASE : les six positions du TIME CONSTANT (crans)
    auto tcKnob = [&] (int param, float x, float y, std::vector<float> degs, std::function<int()> get, std::function<void (int)> set)
    {
        auto* k = add (param, x, y, 64, degs.front(), degs.back() - degs.front(), [] (float) { return 0.0f; }, [] (float) { return 0.0f; });
        const float a0 = degs.front(), sw = degs.back() - degs.front();
        k->customPos = [get, degs, a0, sw] { return (degs[(size_t) juce::jlimit (1, 6, get()) - 1] - a0) / sw; };
        k->customSet = [set, degs, a0, sw] (float p)
        {
            const float a = a0 + p * sw;
            int best = 1;
            for (int i = 2; i <= 6; ++i) if (std::abs (degs[(size_t) i - 1] - a) < std::abs (degs[(size_t) best - 1] - a)) best = i;
            set (best);
        };
    };
    tcKnob (pFairAttTc, 763.5f, 779.5f, { 273.4f, 305, 341.6f, 380.1f, 416.6f, 446.7f },
            [this] { const int a = (int) std::lround (proc.value (pFairAttTc)); return a >= 1 ? a : (int) std::lround (proc.value (pTimeConst)); },
            [this] (int i) { proc.setValue (pFairAttTc, (float) i); });
    tcKnob (pTimeConst, 1017.5f, 781.5f, { 270.9f, 305.4f, 342, 379.2f, 414.9f, 448 },
            [this] { return (int) std::lround (proc.value (pTimeConst)); },
            [this] (int i) { proc.setValue (pTimeConst, (float) i); });

    // METER : levier vers GAIN REDUCTION ou vers OUTPUT LEVEL (clic aussi sur les libellés)
    {
        Button b { rect (210, 948, 278, 1016), -1, 0, false, "" };
        b.action = 18; b.spriteOff = "fair_tog_a.png"; b.spriteOn = "fair_tog_b.png";
        buttons.push_back (b);
        Button c { rect (110, 962, 212, 1008), -1, 0, false, "" }; c.action = 2; c.invisible = true; buttons.push_back (c);
        Button d { rect (284, 962, 372, 1008), -1, 2, false, "" }; d.action = 2; d.invisible = true; buttons.push_back (d);
    }
    // AUTO RELEASE : voyant des positions 5 et 6 ; un clic y passe (ou revient en 4)
    leds.push_back ({ rect (998, 969, 1026, 997), [this] { return proc.value (pTimeConst) >= 4.5f ? 1.0f : 0.0f; }, false });
    {
        Button l { rect (930, 925, 1095, 1010), -1, 0, false, "" }; l.action = 17; l.invisible = true;
        buttons.push_back (l);
    }
    for (auto p : { juce::Point<float> { 192, 1170 }, { 312, 1170 }, { 943, 1170 }, { 1062, 1170 } })
        tubes.push_back (img (p.x, p.y));

    // vu-mètre : relevé sur l'image (centre 624,8 ; 730,9)
    vu.db = { -30, -20, -15, -10, -8, -6, -4, -2, 0 };
    vu.deg = { -33.8f, -22.8f, -15.2f, -5.8f, 1.8f, 8.9f, 17.1f, 25.3f, 34.2f };
    vu.pivot = img (624.8f, 730.9f);
    vu.r0 = S (214); vu.r1 = S (345); vu.w = S (4.0f);
    vu.minDeg = -37; vu.maxDeg = 37; vu.degPerDbOver = 1.0f;
    vu.clip.addRoundedRectangle (rect (380, 330, 878, 522), S (40));
    vu.limText = rect (430, 474, 560, 498);
}

void FacadeView::buildVariMuV()
{
    bg = look::image ("varimu_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 190.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, float R, float a0, float sweep, std::function<float (float)> toVal,
                    std::function<float (float)> toPos, juce::Rectangle<float> box)
    {
        Knob k { param, img (x, y), S (R + 10), a0, sweep, std::move (toVal), std::move (toPos), Style::FetBig };
        k.p0 = S (R > 40 ? 18 : 8); k.p1 = S (R > 40 ? R - 8 : R - 4); k.pw = S (R > 40 ? 9 : 6);
        k.valueBox = box; k.goldValue = true;
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    auto tab = [] (std::vector<float> vals, std::vector<float> degs) { return tableMap (vals, degs, true); };

    add (pThreshold, 360, 711, 67, 241, 239, [] (float p) { return -30.0f + 30.0f * p; }, [] (float v) { return (v + 30.0f) / 30.0f; },
         rect (306, 782, 418, 816));
    { auto [tv, tp] = tab ({ 1, 1.5f, 2, 3, 4, 6, 10 }, { 245, 282, 319, 360, 403.7f, 437, 473.8f });
      add (pVmRatio, 629, 713, 58, 245, 228.8f, tv, tp, rect (580, 778, 676, 812)); }
    add (pOutput, 899, 709, 67, 241, 239, [] (float p) { return -20.0f + 40.0f * p; }, [] (float v) { return (v + 20.0f) / 40.0f; },
         rect (846, 782, 950, 816));
    { auto [tv, tp] = tab ({ 5, 15, 25, 35, 50, 70 }, { 250, 284, 321.7f, 364.5f, 406, 437 });
      add (pVmAttack, 376.5f, 996.5f, 66, 250, 187, tv, tp, rect (320, 1064, 434, 1098)); }
    { auto [tv, tp] = tab ({ 50, 100, 300, 600, 1200, 5000 }, { 274.2f, 306.8f, 361.5f, 414.8f, 445.9f, 475.2f });
      add (pVmRelease, 876.5f, 995.5f, 66, 274.2f, 201, tv, tp, rect (826, 1064, 930, 1098)); }

    // gains d'entrée et de sortie, dans les colonnes de mesure
    faceTrims = true;
    for (auto [param, x] : { std::pair<int, float> { pTrimIn, 110.5f }, { pTrimOut, 1140.5f } })
    {
        auto* pr = proc.param (param);
        add (param, x, 966.5f, 34, 225, 270, [pr] (float p) { return pr->convertFrom0to1 (p); },
             [pr] (float v) { return pr->convertTo0to1 (v); }, rect (x - 34, 1011, x + 34, 1041));
    }
    faceInMeter = rect (108, 472, 162, 884);
    faceOutMeter = rect (1133, 472, 1184, 884);
    for (auto [db, y] : { std::pair<float, float> { 6, 474 }, { 0, 511 }, { -6, 548 }, { -12, 586 }, { -18, 624 }, { -24, 662 },
                          { -30, 700 }, { -36, 737 }, { -42, 774 }, { -48, 810 }, { -54, 847 }, { -60, 884 } })
        meterScale.push_back ({ db, img (0, y).y });

    // AUTO GAIN / AUTO RELEASE : pastilles allumées ou éteintes
    for (auto [y0, y1, param, text] : { std::tuple<float, float, int, const char*> { 970, 1010, pAutoGain, "ON" }, { 1053, 1092, pAutoRelease, "AUTO" } })
    {
        Button b { rect (575, y0, 679, y1), param, 1, true, text };
        b.spriteOff = "varimu_pill_off.png"; b.spriteOn = "varimu_pill_on.png";
        buttons.push_back (b);
    }
    for (auto p : { juce::Point<float> { 172, 320 }, { 262, 320 }, { 990, 320 }, { 1082, 320 } })
        tubes.push_back (img (p.x, p.y));

    // vu-mètre : relevé sur l'image (centre 621,4 ; 747,8) ; l'aiguille s'arrête au-dessus de « COMPRESSION »
    vu.db = { -30, -20, -10, -7, -5, -3, -2, -1, 0 };
    vu.deg = { -35.7f, -26.0f, -13.7f, -6.8f, 1.5f, 10.6f, 18.1f, 25.2f, 35.7f };
    vu.pivot = img (621.4f, 747.8f);
    vu.r0 = S (238); vu.r1 = S (332); vu.w = S (4.0f);
    vu.minDeg = -38; vu.maxDeg = 38; vu.degPerDbOver = 4.0f;
    vu.clip.addRoundedRectangle (rect (362, 376, 896, 565), S (22));
    vu.limText = rect (380, 540, 520, 562);
}

void FacadeView::buildShadowMaster()
{
    bg = look::image ("shadow_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 176.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, float R, std::function<float (float)> toVal, std::function<float (float)> toPos, juce::Rectangle<float> box)
    {
        Knob k { param, img (x, y), S (R + 10), 220, 280, std::move (toVal), std::move (toPos), Style::FetBig };
        k.p0 = S (8); k.p1 = S (R - 3); k.pw = S (R > 44 ? 7 : 6);
        k.valueBox = box;
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    auto steps = [] (std::vector<float> vals)
    {
        const float n = (float) (vals.size() - 1);
        return std::pair<std::function<float (float)>, std::function<float (float)>> {
            [vals, n] (float p) { return vals[(size_t) juce::jlimit (0, (int) n, juce::roundToInt (p * n))]; },
            [vals, n] (float v)
            {
                size_t best = 0;
                for (size_t i = 1; i < vals.size(); ++i)
                    if (std::abs (std::log (v / vals[i])) < std::abs (std::log (v / vals[best]))) best = i;
                return (float) best / n;
            } };
    };
    add (pThreshold, 432.5f, 672.5f, 49, [] (float p) { return -40.0f + 40.0f * p; }, [] (float v) { return (v + 40.0f) / 40.0f; }, rect (388, 728, 478, 758));
    { auto [tv, tp] = steps ({ 1.2f, 2, 3, 4, 6, 10 });           add (pRatio, 647.5f, 674.5f, 47, tv, tp, rect (604, 728, 692, 758)); }
    add (pOutput, 865.5f, 671.5f, 47, [] (float p) { return -20.0f + 40.0f * p; }, [] (float v) { return (v + 20.0f) / 40.0f; }, rect (824, 728, 912, 758));
    add (pKnee, 431.5f, 859.5f, 40, [] (float p) { return 24.0f * p; }, [] (float v) { return v / 24.0f; }, rect (394, 908, 472, 938));
    { auto [tv, tp] = steps ({ 0.1f, 0.3f, 1, 3, 10, 30 });       add (pAttack, 644.5f, 858.5f, 42, tv, tp, rect (600, 908, 696, 938)); }
    { auto [tv, tp] = steps ({ 100, 250, 500, 800, 1200 });       add (pRelease, 864.5f, 861.5f, 40, tv, tp, rect (824, 908, 912, 938)); }
    {
        // TRANSFORMER : IRON (à gauche), NICKEL (en haut), STEEL (à droite)
        Knob k { pXfmr, img (171.5f, 831.5f), S (60), 300, 120,
                 [] (float p) { const int i = juce::roundToInt (p * 2.0f); return i == 0 ? 1.0f : i == 1 ? 0.0f : 2.0f; },
                 [] (float v) { const int c = (int) std::lround (v); return c == 1 ? 0.0f : c == 0 ? 0.5f : 1.0f; }, Style::Chicken };
        k.p0 = S (10); k.p1 = S (50); k.pw = S (4);
        knobs.push_back (std::move (k));
    }

    // étages : OPTICAL (garde son seuil quand on le coupe), DISCRETE
    {
        Button o { rect (127, 487, 251, 551), pOptThr, 1, false, "OPTICAL\n(Stage 1)" };
        o.action = 19; o.spriteOff = "shadow_stage_off.png"; o.spriteOn = "shadow_stage_on.png";
        buttons.push_back (o);
        Button d { rect (127, 562, 251, 626), pSmDiscrete, 1, true, "DISCRETE\n(Stage 2)" };
        d.spriteOff = "shadow_stage_off.png"; d.spriteOn = "shadow_stage_on.png";
        buttons.push_back (d);
        Button t { rect (122, 336, 222, 458), -1, 0, false, "" };
        t.action = 20; t.spriteOff = "shadow_tog_b.png"; t.spriteOn = "shadow_tog_a.png";
        buttons.push_back (t);
    }
    leds.push_back ({ rect (104, 510, 118, 524), [this] { return proc.value (pOptThr) >= 0.5f ? 1.0f : 0.0f; }, false });
    leds.push_back ({ rect (103, 587, 117, 601), [this] { return proc.value (pSmDiscrete) >= 0.5f ? 1.0f : 0.0f; }, false });
    for (auto [y0, y1, param, text] : { std::tuple<float, float, int, const char*> { 625, 670, pAutoGain, "ON" }, { 815, 860, pAutoRelease, "AUTO" } })
    {
        Button b { rect (1024, y0, 1149, y1), param, 1, true, text };
        b.spriteOff = "shadow_pill_off.png"; b.spriteOn = "shadow_pill_on.png";
        buttons.push_back (b);
    }
    tubes.push_back (img (348, 430));
    tubes.push_back (img (1158, 430));

    // deux vu-mètres (gauche / droite), relevés sur l'image ; un clic change la mesure
    vu.db = { -30, -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
    vu.deg = { -41.0f, -29.8f, -19.4f, -10.5f, -2.4f, 5.8f, 11.5f, 17.0f, 22.8f, 30.0f, 35.8f, 41.6f };
    vu.stereo = true;
    vu.pivot = img (564.2f, 583.8f);
    vu.pivot2 = img (949.2f, 583.8f);
    vu.r0 = S (92); vu.r1 = S (196); vu.w = S (4.0f);
    vu.minDeg = -44; vu.maxDeg = 44; vu.degPerDbOver = 5.0f;
    vu.clip.addRoundedRectangle (rect (394, 354, 734, 503), S (26));
    vu.clip2.addRoundedRectangle (rect (779, 354, 1119, 503), S (26));
    vu.modeText = rect (596, 466, 728, 486);
    vu.cyclesModes = true;
    for (float x0 : { 394.0f, 779.0f })
    {
        Button v { rect (x0, 354, x0 + 340, 503), -1, 0, false, "" }; v.action = 6; v.invisible = true;
        buttons.push_back (v);
    }
}

void FacadeView::buildN3309()
{
    bg = look::image ("n3309_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 214.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, float R, float a0, float sweep, std::function<float (float)> toVal,
                    std::function<float (float)> toPos, juce::Rectangle<float> box)
    {
        Knob k { param, img (x, y), S (R + 10), a0, sweep, std::move (toVal), std::move (toPos), Style::Silver };
        k.p0 = S (4); k.p1 = S (R - 4); k.pw = S (5.5f);
        k.valueBox = box; k.whiteValue = true;
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    auto steps = [] (std::vector<float> vals)
    {
        const float n = (float) (vals.size() - 1);
        return std::pair<std::function<float (float)>, std::function<float (float)>> {
            [vals, n] (float p) { return vals[(size_t) juce::jlimit (0, (int) n, juce::roundToInt (p * n))]; },
            [vals, n] (float v)
            {
                size_t best = 0;
                for (size_t i = 1; i < vals.size(); ++i)
                    if (std::abs (std::log (v / vals[i])) < std::abs (std::log (v / vals[best]))) best = i;
                return (float) best / n;
            } };
    };
    auto logMap = [] (float lo, float hi)
    {
        return std::pair<std::function<float (float)>, std::function<float (float)>> {
            [lo, hi] (float p) { return lo * std::pow (hi / lo, p); },
            [lo, hi] (float v) { return std::log (juce::jlimit (lo, hi, v) / lo) / std::log (hi / lo); } };
    };
    // THRESHOLD : −38 à −8 dB (−20 à +10 dBu) ; MAKE UP : 0 à +20 dB
    add (pThreshold, 320.5f, 694.5f, 48, 235, 251, [] (float p) { return -38.0f + 30.0f * p; }, [] (float v) { return (v + 38.0f) / 30.0f; },
         rect (280, 746, 364, 774));
    { auto [tv, tp] = steps ({ 1.5f, 2, 3, 4, 6 });          add (pRatio, 528.5f, 693.5f, 47, 235, 251, tv, tp, rect (490, 746, 570, 774)); }
    add (pOutput, 744.5f, 693.5f, 48, 235, 251, [] (float p) { return 20.0f * p; }, [] (float v) { return v / 20.0f; }, rect (704, 746, 788, 774));
    add (pKnee, 319.5f, 875.5f, 47, 235, 251, [] (float p) { return 24.0f * p; }, [] (float v) { return v / 24.0f; }, rect (284, 928, 358, 954));
    { auto [tv, tp] = logMap (1.0f, 20.0f);                    add (pN33Attack, 529.5f, 874.5f, 48, 235, 251, tv, tp, rect (490, 928, 570, 954)); }
    { auto [tv, tp] = steps ({ 100, 400, 800, 1500 });        add (pRelease, 745.5f, 875.5f, 48, 235, 251, tv, tp, rect (706, 928, 790, 954)); }
    {
        auto* mix = add (pMix, 826.4f, 1058.4f, 44, 238, 244, [] (float p) { return 100.0f * p; }, [] (float v) { return v / 100.0f; },
                         rect (792, 1108, 862, 1134));
        mix->style = Style::FetRing; mix->ringR = S (47.8f); mix->darkPointer = true; mix->p1 = S (40);
    }
    // gains d'entrée et de sortie, dans les colonnes de mesure (anneau orange)
    faceTrims = true;
    for (auto [param, x, y] : { std::tuple<int, float, float> { pTrimIn, 105.8f, 886.9f }, { pTrimOut, 1154.1f, 887.5f } })
    {
        auto* pr = proc.param (param);
        auto* k = add (param, x, y, 36, 225, 270, [pr] (float p) { return pr->convertFrom0to1 (p); }, [pr] (float v) { return pr->convertTo0to1 (v); },
                       rect (x - 36, 930, x + 36, 960));
        k->style = Style::FetRing; k->ringR = S (39.1f); k->darkPointer = true; k->p1 = S (32);
    }
    faceInMeter = rect (101, 426, 143, 806);
    faceOutMeter = rect (1156, 426, 1198, 806);
    for (auto [db, y] : { std::pair<float, float> { 6, 426 }, { 0, 472 }, { -6, 515 }, { -12, 557 }, { -18, 600 },
                          { -24, 642 }, { -36, 701 }, { -48, 751 }, { -60, 806 } })
        meterScale.push_back ({ db, img (0, y).y });
    meterSeg = S (9.4f);

    // touches
    auto key = [&] (float x0, float y0, float x1, float y1, int param, float value, const char* text, bool toggle)
    {
        Button b { rect (x0, y0, x1, y1), param, value, toggle, text };
        b.spriteOff = "n3309_key_off.png"; b.spriteOn = "n3309_key_on.png";
        buttons.push_back (b);
    };
    key (922.5f, 464, 1012.5f, 507.5f, pLimit, 1, "ON", true);
    key (894, 670, 1011, 716, pAutoGain, 1, "ON", true);
    key (894, 852.5f, 1011, 897.5f, pAutoRelease, 1, "AUTO", true);
    key (222.5f, 1030, 307.5f, 1074, pDist, 0, "OFF", false);
    key (326, 1030, 415, 1074, pDist, 1, "SOFT", false);
    key (434, 1030, 522.5f, 1074, pDist, 2, "HARD", false);

    // vu-mètre : relevé sur l'image (centre 596,7 ; 707,8) ; un clic change la mesure
    vu.db = { -30, -24, -20, -16, -12, -8, -4, 0 };
    vu.deg = { -38.5f, -27.6f, -17.3f, -6.2f, 4.4f, 16.0f, 28.0f, 39.6f };
    vu.pivot = img (596.7f, 707.8f);
    vu.r0 = S (198); vu.r1 = S (298); vu.w = S (3.6f);
    vu.minDeg = -41; vu.maxDeg = 42; vu.degPerDbOver = 3.0f;
    vu.clip.addRoundedRectangle (rect (352, 366, 830, 548), S (14));
    vu.modeText = rect (620, 488, 800, 508);
    vu.modeTextAltOnly = true;
    vu.limText = rect (372, 528, 480, 546);
    vu.cyclesModes = true;
    {
        Button v { rect (352, 366, 830, 548), -1, 0, false, "" }; v.action = 6; v.invisible = true;
        buttons.push_back (v);
    }
}

void FacadeView::buildZenerX()
{
    bg = look::image ("zener_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 205.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, float R, float a0, float sweep, std::function<float (float)> toVal,
                    std::function<float (float)> toPos, juce::Rectangle<float> box, bool big)
    {
        Knob k { param, img (x, y), S (R + 8), a0, sweep, std::move (toVal), std::move (toPos), Style::FetBig };
        k.p0 = S (big ? 22 : 4); k.p1 = S (R - 2); k.pw = S (big ? 6.5f : 6);
        k.valueBox = box; k.whiteValue = true;
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    auto listKnob = [&] (int param, float x, float y, float R, juce::Rectangle<float> box, std::function<const std::vector<float>&()> list)
    {
        auto* k = add (param, x, y, R, 227, 270, [] (float) { return 0.0f; }, [] (float) { return 0.0f; }, box, false);
        k->customPos = [this, param, list]
        {
            const auto& l = list();
            const float v = proc.value (param);
            size_t best = 0;
            for (size_t i = 1; i < l.size(); ++i) if (std::abs (std::log (v / l[i])) < std::abs (std::log (v / l[best]))) best = i;
            return (float) best / (float) (l.size() - 1);
        };
        k->customSet = [this, param, list] (float p)
        {
            const auto& l = list();
            proc.setValue (param, l[(size_t) juce::jlimit (0, (int) l.size() - 1, juce::roundToInt (p * (float) (l.size() - 1)))]);
        };
    };
    static const std::vector<float> att { 5, 8, 12, 18, 25, 37, 50, 62, 75, 87, 100 };
    static const std::vector<float> att2 { 28, 47, 68, 100, 125, 210, 285, 350, 425, 495, 570 };
    static const std::vector<float> rel { 10, 25, 50, 65, 75, 100, 125, 150, 200, 250, 300, 350, 400, 450, 500, 625, 750, 1000, 1250, 1500, 2000 };

    add (pThreshold, 327.5f, 810.5f, 50, 227, 270, [] (float p) { return -40.0f + 40.0f * p; }, [] (float v) { return (v + 40.0f) / 40.0f; },
         rect (276, 862, 380, 894), true);
    {
        auto logMap = [] (float lo, float hi) { return std::pair<std::function<float (float)>, std::function<float (float)>> {
            [lo, hi] (float p) { return lo * std::pow (hi / lo, p); },
            [lo, hi] (float v) { return std::log (juce::jlimit (lo, hi, v) / lo) / std::log (hi / lo); } }; };
        auto [tv, tp] = logMap (1.5f, 20.0f);
        add (pZxRatio, 532.5f, 807.5f, 52, 227, 270, tv, tp, rect (494, 862, 574, 894), true);
    }
    add (pOutput, 735.5f, 807.5f, 52, 227, 270, [] (float p) { return -20.0f + 40.0f * p; }, [] (float v) { return (v + 20.0f) / 40.0f; },
         rect (696, 862, 786, 894), true);
    add (pKnee, 324.5f, 987.5f, 44, 227, 270, [] (float p) { return 24.0f * p; }, [] (float v) { return v / 24.0f; }, rect (288, 1032, 364, 1064), false);
    listKnob (pAttack, 532.5f, 987.5f, 44, rect (488, 1032, 578, 1064), [this]() -> const std::vector<float>& { return proc.value (pZenerMode) > 0.5f && proc.value (pZenerMode) < 1.5f ? att2 : att; });
    listKnob (pRelease, 744.5f, 984.5f, 44, rect (704, 1032, 788, 1064), []() -> const std::vector<float>& { return rel; });
    {
        // THD (ZENER) : OFF, 1 … 5 (2, 4 … 10 sur le réglage)
        static const std::vector<float> deg { 264, 300, 338, 377, 417, 460 };
        auto* k = add (pThd, 971.5f, 659.5f, 46, 264, 196, [] (float) { return 0.0f; }, [] (float) { return 0.0f; }, {}, false);
        k->customPos = [this] { const int i = juce::jlimit (0, 5, juce::roundToInt (proc.value (pThd) / 2.0f)); return (deg[(size_t) i] - 264.0f) / 196.0f; };
        k->customSet = [this] (float p)
        {
            const float a = 264.0f + p * 196.0f;
            int best = 0;
            for (int i = 1; i < 6; ++i) if (std::abs (deg[(size_t) i] - a) < std::abs (deg[(size_t) best] - a)) best = i;
            proc.setValue (pThd, 2.0f * (float) best);
        };
    }
    // gains d'entrée et de sortie
    faceTrims = true;
    for (auto [param, x, y] : { std::tuple<int, float, float> { pTrimIn, 100.5f, 963.5f }, { pTrimOut, 1167.5f, 961.5f } })
    {
        auto* pr = proc.param (param);
        add (param, x, y, 38, 235, 249, [pr] (float p) { return pr->convertFrom0to1 (p); }, [pr] (float v) { return pr->convertTo0to1 (v); },
             rect (x - 34, 1013, x + 34, 1044), false);
    }
    faceInMeter = rect (103, 449, 153, 859);
    faceOutMeter = rect (1158, 449, 1208, 859);
    for (auto [db, y] : { std::pair<float, float> { 6, 452 }, { 0, 494 }, { -6, 535 }, { -12, 575 }, { -18, 615 },
                          { -24, 656 }, { -36, 720 }, { -48, 778 }, { -60, 836 } })
        meterScale.push_back ({ db, img (0, y).y });

    // touches
    auto key = [&] (float x0, float y0, float x1, float y1, int param, float value, const char* text, int action, bool toggle = false)
    {
        Button b { rect (x0, y0, x1, y1), param, value, toggle, text };
        b.action = action; b.spriteOff = "zener_key_off.png"; b.spriteOn = "zener_key_on.png";
        buttons.push_back (b);
    };
    key (409, 375, 565, 411, -1, 0, "METER", 21);
    key (570, 375, 724, 411, -1, 1, "GRAPH", 21);
    key (885, 460, 971, 506, pZenerMode, 0, "COMP", 22);
    key (980, 460, 1064, 506, pZenerMode, 2, "LIMIT", 22);
    key (874, 777.5f, 940, 819, pZxChar, 0, "SMOOTH", 0);
    key (942.5f, 777.5f, 1011, 819, pZxChar, 1, "CLASSIC", 0);
    key (1013, 777.5f, 1074, 819, pZxChar, 2, "PUSH", 0);
    key (927.5f, 886.5f, 1023.5f, 926, pAutoGain, 1, "ON", 0, true);
    key (927.5f, 985, 1023.5f, 1025, pAutoRelease, 1, "AUTO", 0, true);

    // vu-mètre : relevé sur l'image (centre 552,7 ; 770,3) ; GRAPH dessine la courbe dans le cadran
    vu.db = { -50, -40, -30, -20, -10, -5, 0 };
    vu.deg = { -45.0f, -34.4f, -24.2f, -15.4f, -7.6f, 10.5f, 43.0f };
    vu.pivot = img (552.7f, 770.3f);
    vu.r0 = S (178); vu.r1 = S (278); vu.w = S (3.6f);
    vu.minDeg = -47; vu.maxDeg = 45; vu.degPerDbOver = 2.0f;
    vu.clip.addRoundedRectangle (rect (278, 450, 818, 660), S (26));
    vu.graphRect = rect (300, 460, 796, 650);
    vu.limText = rect (300, 470, 440, 494);

    // sous-titre réécrit sans référence de marque
    faceExtra = [this, rect] (juce::Graphics& g)
    {
        g.setColour (juce::Colour (0xffe8dcc4));
        g.setFont (look::font (S (21), 600).withExtraKerningFactor (0.42f));
        g.drawText ("ZENER-DIODE COMPRESSOR / LIMITER", rect (300, 314, 956, 342), juce::Justification::centred);
    };
}

void FacadeView::buildProCX()
{
    bg = look::image ("procx_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 224.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto logMap = [] (float lo, float hi)
    {
        return std::pair<std::function<float (float)>, std::function<float (float)>> {
            [lo, hi] (float p) { return lo * std::pow (hi / lo, p); },
            [lo, hi] (float v) { return std::log (juce::jlimit (lo, hi, v) / lo) / std::log (hi / lo); } };
    };
    auto add = [&] (int param, float x, float y, float ringR, juce::uint32 colour, std::function<float (float)> toVal,
                    std::function<float (float)> toPos, juce::Rectangle<float> box)
    {
        Knob k { param, img (x, y), S (ringR + 6), 225, 270, std::move (toVal), std::move (toPos), Style::FetRing };
        k.ringR = S (ringR); k.ringCol = juce::Colour (colour); k.trackCol = juce::Colour (0xffd2d4d8);
        k.p0 = S (ringR * 0.33f); k.p1 = S (ringR * 0.86f); k.pw = S (6);
        k.valueBox = box; k.valueColour = juce::Colour (0xff2a2b2e); k.whiteValue = true;
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    add (pThreshold, 293.8f, 913.7f, 61.5f, 0xff22c3ea, [] (float p) { return -60.0f + 60.0f * p; }, [] (float v) { return (v + 60.0f) / 60.0f; },
         rect (234, 976, 354, 1010));
    { auto [tv, tp] = logMap (1.0f, 40.0f);     add (pRatio, 468.5f, 914.5f, 61.5f, 0xff5acd48, tv, tp, rect (410, 976, 526, 1010)); }
    { auto [tv, tp] = logMap (0.02f, 300.0f);   add (pAttack, 638.1f, 913.8f, 61.5f, 0xff8b5cf2, tv, tp, rect (580, 976, 690, 1010)); }
    { auto [tv, tp] = logMap (5.0f, 5000.0f);   add (pRelease, 806.8f, 913.9f, 61.5f, 0xff8b5cf2, tv, tp, rect (750, 976, 862, 1010)); }
    add (pOutput, 973.2f, 913.8f, 61.5f, 0xfff4a320, [] (float p) { return -20.0f + 40.0f * p; }, [] (float v) { return (v + 20.0f) / 40.0f; },
         rect (914, 976, 1032, 1010));
    faceTrims = true;
    for (auto [param, x] : { std::pair<int, float> { pTrimIn, 97.0f }, { pTrimOut, 1164.3f } })
    {
        auto* pr = proc.param (param);
        add (param, x, 885.5f, 47, 0xfff4a320, [pr] (float p) { return pr->convertFrom0to1 (p); }, [pr] (float v) { return pr->convertTo0to1 (v); },
             rect (x - 40, 936, x + 40, 968));
    }
    faceInMeter = rect (80, 322, 141, 781);
    faceOutMeter = rect (1148, 322, 1211, 781);
    {
        const float dbs[] { 6, 0, -6, -12, -18, -24, -30, -36, -42, -48, -54, -60 };
        const float ys[] { 325, 372, 417, 461, 504, 546, 589, 628, 667, 706, 744, 781 };
        for (int i = 0; i < 12; ++i) meterScale.push_back ({ dbs[i], img (0, ys[i]).y });
    }

    // onglets de l'écran, KNEE, interrupteurs, STYLE
    const char* tabs[] { "GRAPH", "METER", "SIDE CHAIN" };
    const float tx[4] { 217, 344.5f, 481.5f, 621 };
    for (int i = 0; i < 3; ++i)
    {
        Button b { rect (tx[i], 246, tx[i + 1], 280), -1, (float) i, false, tabs[i] };
        b.action = 24; b.look = 3;
        buttons.push_back (b);
    }
    const char* knee[] { "SOFT", "MED", "HARD" };
    const float kx[4] { 59, 149.5f, 237, 325 };
    const float kv[3] { 12, 6, 0 };
    for (int i = 0; i < 3; ++i)
    {
        Button b { rect (kx[i], 1104, kx[i + 1], 1142), pKnee, kv[i], false, knee[i] };
        b.action = 25; b.look = 2;
        buttons.push_back (b);
    }
    {
        Button la { rect (404, 1107, 467, 1141), -1, 0, false, "" }; la.look = 1; la.action = 27; buttons.push_back (la);
        Button ag { rect (644, 1107, 711, 1141), pAutoGain, 1, true, "" }; ag.look = 1; buttons.push_back (ag);
        Button ar { rect (851, 1107, 917, 1141), pPcAutoRel, 1, true, "" }; ar.look = 1; ar.action = 26; buttons.push_back (ar);
        const char* styles[] { "Clean", "Classic", "Bus", "Punch", "Opto", "Vocal", "Mastering", "Pumping" };
        Button st { rect (1033, 1102, 1206, 1143), pProMode, 0, false, styles[juce::jlimit (0, 7, (int) std::lround (proc.value (pProMode)))] };
        st.look = 4; st.action = 23; buttons.push_back (st);
    }

    // SIDE CHAIN : réglages dans l'écran
    if (proc.pcTab == 2)
    {
        auto at = [&] (float x, float y) { return img (x, y); };
        addFlatButtons (pScExt, rect (250, 360, 510, 396), { "INTERNE", "EXTERNE" }, { 0, 1 });
        addFlatButtons (pScFilt, rect (570, 360, 1000, 396), { "OFF", "HP", "LP", "BP" }, { 0, 1, 2, 3 });
        addFlatButtons (pDetector, rect (250, 460, 510, 496), { "PEAK", "RMS" }, { 0, 1 });
        addFlatKnob (pScFreq, at (640, 560), S (34), "FREQUENCY");
        addFlatKnob (pScHpf, at (800, 560), S (34), "HPF");
        addFlatKnob (pInput, at (330, 640), S (34), "INPUT (DRIVE)");
        buttons.push_back ({ rect (890, 700, 1000, 736), pScListen, 1, true, "LISTEN" });
    }
    faceExtra = [this] (juce::Graphics& g) { paintProDisplay (g); };
}

void FacadeView::paintProDisplay (juce::Graphics& g)
{
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    const juce::Colour orange (0xfff6a623), grid (0xff34373c), lbl (0xffc9cbd0);
    // lectures crête au-dessus des mesures
    g.setColour (juce::Colour (0xff2a2b2e));
    g.setFont (look::font (S (24), 600));
    auto peak = [] (const float* l) { const float v = juce::jmax (l[0], l[1]); return v <= -59.5f ? juce::String ("-inf") : juce::String (v, 1) + " dB"; };
    g.drawText (peak (inLvl), rect (50, 274, 146, 302), juce::Justification::centred);
    g.drawText (peak (outLvl), rect (1114, 274, 1214, 302), juce::Justification::centred);
    // LOOKAHEAD : pas encore disponible
    g.setColour (juce::Colour (0xffa9acb2));
    g.setFont (look::font (S (21), 500));
    g.drawText (juce::String::fromUTF8 ("bientôt"), rect (480, 1110, 560, 1138), juce::Justification::centredLeft);

    const auto panel = rect (203, 300, 1052, 782);
    g.setColour (juce::Colour (0xff1c1e21));
    g.fillRoundedRectangle (panel, S (10));
    const int tab = proc.pcTab;
    if (tab == 2)
    {
        // SIDE CHAIN : les réglages sont dessinés par-dessus ; ici leurs titres
        g.setColour (lbl);
        g.setFont (look::font (S (20), 700));
        g.drawText ("SOURCE", rect (250, 330, 510, 354), juce::Justification::centredLeft);
        g.drawText ("FILTRE", rect (570, 330, 1000, 354), juce::Justification::centredLeft);
        g.drawText (juce::String::fromUTF8 ("DÉTECTION"), rect (250, 430, 510, 454), juce::Justification::centredLeft);
        return;
    }

    // réduction de gain : barre à droite (0 à −30 dB)
    {
        const auto bar = rect (975, 350, 991, 705);
        g.setColour (juce::Colour (0xff2c2f33));
        g.fillRoundedRectangle (bar, S (3));
        const float gr = juce::jlimit (0.0f, 30.0f, -grLvl);
        g.setColour (orange);
        g.fillRoundedRectangle (bar.withHeight (bar.getHeight() * gr / 30.0f), S (3));
        g.setColour (lbl);
        g.setFont (look::font (S (19), 500));
        g.drawText ("GR", rect (980, 312, 1024, 336), juce::Justification::centredLeft);
        for (int d = 0; d <= 30; d += 3)
        {
            const float y = bar.getY() + bar.getHeight() * (float) d / 30.0f;
            g.drawText (juce::String::fromUTF8 (d == 0 ? "-0" : "\xe2\x88\x92") + (d == 0 ? juce::String() : juce::String (d)),
                        juce::Rectangle<float> (img (1004, 0).x, y - S (10), S (50), S (20)), juce::Justification::centredLeft);
        }
    }

    const auto plot = rect (297, 332, 932, 712);
    if (tab == 1)
    {
        // METER : entrée, réduction, sortie en barres horizontales
        const char* names[] { "INPUT", "GAIN REDUCTION", "OUTPUT" };
        for (int i = 0; i < 3; ++i)
        {
            const float y = plot.getY() + plot.getHeight() * (0.12f + 0.3f * (float) i);
            const auto bar = juce::Rectangle<float> (plot.getX(), y + S (24), plot.getWidth(), S (30));
            g.setColour (lbl);
            g.setFont (look::font (S (20), 600));
            g.drawText (names[i], bar.withY (y).withHeight (S (22)), juce::Justification::centredLeft);
            g.setColour (juce::Colour (0xff2c2f33));
            g.fillRoundedRectangle (bar, S (4));
            float v = 0, f = 0;
            if (i == 1) { v = grLvl; f = juce::jlimit (0.0f, 1.0f, -grLvl / 30.0f); }
            else { v = juce::jmax ((i == 0 ? inLvl : outLvl)[0], (i == 0 ? inLvl : outLvl)[1]); f = juce::jlimit (0.0f, 1.0f, (v + 60.0f) / 66.0f); }
            g.setColour (i == 1 ? orange : juce::Colour (0xff4ccd3e));
            if (i == 1) g.fillRoundedRectangle (bar.withLeft (bar.getRight() - bar.getWidth() * f), S (4));
            else g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * f), S (4));
            g.setColour (lbl);
            g.drawText (juce::String (v, 1) + " dB", bar.withY (y).withHeight (S (22)), juce::Justification::centredRight);
        }
        return;
    }

    // GRAPH : courbe de compression
    constexpr float lo = -60.0f, hi = 0.0f;
    auto X = [&] (float db) { return plot.getX() + (db - lo) / (hi - lo) * plot.getWidth(); };
    auto Y = [&] (float db) { return plot.getBottom() - (juce::jlimit (lo, hi, db) - lo) / (hi - lo) * plot.getHeight(); };
    g.setFont (look::font (S (19), 500));
    for (float db = lo; db <= hi + 0.1f; db += 6.0f)
    {
        g.setColour (grid);
        g.drawVerticalLine ((int) X (db), plot.getY(), plot.getBottom());
        g.drawHorizontalLine ((int) Y (db), plot.getX(), plot.getRight());
        g.setColour (lbl);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (plot.getX() - S (56), Y (db) - S (10), S (46), S (20)), juce::Justification::centredRight);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (X (db) - S (24), plot.getBottom() + S (8), S (48), S (20)), juce::Justification::centred);
    }
    g.drawText ("Input (dB)", juce::Rectangle<float> (plot.getCentreX() - S (80), plot.getBottom() + S (30), S (160), S (22)), juce::Justification::centred);
    {
        juce::Graphics::ScopedSaveState st (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, img (228, 527).x, img (228, 527).y));
        g.drawText ("Output (dB)", juce::Rectangle<float> (img (228, 527).x - S (80), img (228, 527).y - S (11), S (160), S (22)), juce::Justification::centred);
    }
    juce::Path diag;
    diag.startNewSubPath (X (lo), Y (lo));
    diag.lineTo (X (hi), Y (hi));
    juce::Path dashed;
    const float dash[] { S (5), S (5) };
    juce::PathStrokeType (S (1.2f)).createDashedStroke (dashed, diag, dash, 2);
    g.setColour (juce::Colour (0x99c9cbd0));
    g.fillPath (dashed);

    Engine tmp;
    tmp.setParams (interpret (model, proc.values()));
    juce::Path curve, fill;
    for (float db = lo; db <= hi + 0.01f; db += 0.5f)
    {
        const float o = db + tmp.staticGain (db);
        if (db == lo) { curve.startNewSubPath (X (db), Y (o)); fill.startNewSubPath (X (db), plot.getBottom()); }
        curve.lineTo (X (db), Y (o));
        fill.lineTo (X (db), Y (o));
    }
    fill.lineTo (X (hi), plot.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (orange.withAlpha (0.38f), 0, plot.getY(), orange.withAlpha (0.04f), 0, plot.getBottom(), false));
    g.fillPath (fill);
    g.setColour (orange);
    g.strokePath (curve, juce::PathStrokeType (S (3.5f)));
    if (dotIn > lo)
    {
        const float x = X (juce::jmin (dotIn, hi)), y = Y (dotIn + dotGr), r = S (8);
        g.setColour (juce::Colours::white);
        g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
        g.setColour (orange);
        g.drawEllipse (x - r, y - r, 2 * r, 2 * r, S (3));
    }
}

void FacadeView::buildRCRen()
{
    bg = look::image ("rcren_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 232.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto logMap = [] (float lo, float hi)
    {
        return std::pair<std::function<float (float)>, std::function<float (float)>> {
            [lo, hi] (float p) { return lo * std::pow (hi / lo, p); },
            [lo, hi] (float v) { return std::log (juce::jlimit (lo, hi, v) / lo) / std::log (hi / lo); } };
    };
    auto add = [&] (int param, float x, float y, float R, std::function<float (float)> toVal, std::function<float (float)> toPos, juce::Rectangle<float> box)
    {
        Knob k { param, img (x, y), S (R + 10), 225, 270, std::move (toVal), std::move (toPos), Style::FetBig };
        k.p0 = S (14); k.p1 = S (R - 4); k.pw = S (6);
        k.valueBox = box; k.valueColour = juce::Colour (0xff26282e); k.whiteValue = true;
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    add (pThreshold, 339.5f, 738.5f, 54, [] (float p) { return -60.0f + 60.0f * p; }, [] (float v) { return (v + 60.0f) / 60.0f; }, rect (288, 804, 394, 836));
    { auto [tv, tp] = logMap (1.0f, 40.0f);   add (pRatio, 542.5f, 737.5f, 54, tv, tp, rect (500, 804, 588, 836)); }
    add (pOutput, 740.5f, 740.5f, 54, [] (float p) { return -20.0f + 40.0f * p; }, [] (float v) { return (v + 20.0f) / 40.0f; }, rect (692, 804, 792, 836));
    { auto [tv, tp] = logMap (0.5f, 500.0f);  add (pAttack, 406.5f, 961.5f, 50, tv, tp, rect (356, 1023, 460, 1056)); }
    { auto [tv, tp] = logMap (5.0f, 5000.0f); add (pRelease, 668.5f, 962.5f, 48, tv, tp, rect (620, 1023, 720, 1056)); }
    faceTrims = true;
    for (auto [param, x, y] : { std::tuple<int, float, float> { pTrimIn, 128.5f, 977.5f }, { pTrimOut, 1129.5f, 976.5f } })
    {
        auto* pr = proc.param (param);
        add (param, x, y, 40, [pr] (float p) { return pr->convertFrom0to1 (p); }, [pr] (float v) { return pr->convertTo0to1 (v); },
             rect (x - 40, 1028, x + 40, 1060));
    }
    faceInMeter = rect (115, 458, 179, 902);
    faceOutMeter = rect (1117, 458, 1181, 902);
    for (auto [db, y] : { std::pair<float, float> { 6, 460 }, { 0, 508 }, { -6, 553 }, { -12, 598 }, { -18, 643 },
                          { -24, 686 }, { -36, 758 }, { -48, 830 }, { -60, 900 } })
        meterScale.push_back ({ db, img (0, y).y });
    for (auto [y0, y1, param, text] : { std::tuple<float, float, int, const char*> { 730, 781, pAutoGain, "ON" }, { 911, 963, pAutoRelease, "AUTO" } })
    {
        Button b { rect (879, y0, 1003, y1), param, 1, true, text };
        b.spriteOff = "rcren_pill_off.png"; b.spriteOn = "rcren_pill_on.png";
        buttons.push_back (b);
    }
    // barre de réduction de gain (graduations relevées sur l'image) et sous-titre
    faceExtra = [this, rect] (juce::Graphics& g)
    {
        const float dbs[] { -30, -20, -10, -6, -3, -1, 0 };
        const float xs[] { 322, 446, 566, 676, 779, 875, 953 };
        auto X = [&] (float db)
        {
            if (db <= dbs[0]) return img (xs[0], 0).x;
            for (int i = 0; i < 6; ++i)
                if (db <= dbs[i + 1]) return img (xs[i] + (db - dbs[i]) / (dbs[i + 1] - dbs[i]) * (xs[i + 1] - xs[i]), 0).x;
            return img (xs[6], 0).x;
        };
        const auto bar = rect (320, 542, 955, 564);
        g.setColour (juce::Colour (0xff2b2d33));
        g.fillRect (bar);
        const float x0 = X (juce::jmax (-30.0f, grLvl));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8c33c), bar.getX(), 0, juce::Colour (0xfff6e27a), bar.getRight(), 0, false));
        g.fillRect (bar.withLeft (x0));
        g.setColour (juce::Colour (0xff4a4c58));
        g.setFont (look::font (S (21), 500).italicised().withExtraKerningFactor (0.45f));
        g.drawText ("SMOOTH DIGITAL COMPRESSOR", rect (330, 346, 930, 376), juce::Justification::centred);
    };
}

void FacadeView::buildRCVox()
{
    bg = look::image ("rcvox_bg.jpg");
    scale = (float) logicalWidth / 1254.0f;
    imgY0 = 255.0f;
    auto rect = [&] (float x0, float y0, float x1, float y1)
    {
        const auto a = img (x0, y0), b = img (x1, y1);
        return juce::Rectangle<float>::leftTopRightBottom (a.x, a.y, b.x, b.y);
    };
    auto add = [&] (int param, float x, float y, std::function<float (float)> toVal, std::function<float (float)> toPos)
    {
        Knob k { param, img (x, y), S (100), 225, 270, std::move (toVal), std::move (toPos), Style::FetRing };
        k.ringR = S (93); k.ringCol = juce::Colour (0xffe2b4ff); k.trackCol = juce::Colour (0xff3a2352); k.glow = true;
        k.p0 = S (26); k.p1 = S (80); k.pw = S (11);
        knobs.push_back (std::move (k));
        return &knobs.back();
    };
    // COMPRESS : de 0 (MIN) à −36 dB (MAX) ; GAIN : −12 à +12 dB ; MIX : DRY à WET
    add (pThreshold, 352.5f, 921.5f, [] (float p) { return -36.0f * p; }, [] (float v) { return -v / 36.0f; });
    add (pOutput, 635.5f, 922.5f, [] (float p) { return -12.0f + 24.0f * p; }, [] (float v) { return (v + 12.0f) / 24.0f; });
    add (pMix, 915.5f, 921.5f, [] (float p) { return 100.0f * p; }, [] (float v) { return v / 100.0f; });

    faceInMeter = rect (108, 536, 168, 1006);
    faceOutMeter = rect (1136, 536, 1196, 1006);
    for (auto [db, y] : { std::pair<float, float> { 6, 541 }, { 0, 590 }, { -6, 638 }, { -12, 688 }, { -18, 737 },
                          { -24, 786 }, { -36, 858 }, { -48, 928 }, { -60, 1000 } })
        meterScale.push_back ({ db, img (0, y).y });

    const char* names[] { "FAST", "SMOOTH", "NATURAL" };
    const float sx[4] { 302, 500, 740, 956 };
    for (int i = 0; i < 3; ++i)
    {
        Button b { rect (sx[i], 1110, sx[i + 1], 1176), pVoxMode, (float) i, false, names[i] };
        b.look = 5;
        buttons.push_back (b);
    }

    vu.db = { -30, -20, -10, -5, -3, -1, 0 };
    vu.deg = { -31.8f, -19.2f, -5.6f, 5.4f, 15.4f, 24.9f, 32.8f };
    vu.pivot = img (630.0f, 1034.4f);
    vu.r0 = S (360); vu.r1 = S (458); vu.w = S (5.0f);
    vu.needleCol = juce::Colour (0xfff6f0ff);
    vu.minDeg = -34; vu.maxDeg = 34; vu.degPerDbOver = 2.0f;
    vu.clip.addRoundedRectangle (rect (292, 470, 963, 710), S (30));
    vu.limText = rect (320, 670, 470, 696);
    vu.modeText = rect (480, 672, 780, 700);
    vu.modeTextAltOnly = true;
    vu.cyclesModes = true;
    {
        Button v { rect (292, 470, 963, 710), -1, 0, false, "" }; v.action = 6; v.invisible = true;
        buttons.push_back (v);
    }

    faceExtra = [this, rect] (juce::Graphics& g)
    {
        // le cadre du sélecteur de mode, et le mode écrit dans la pastille
        const auto box = rect (300, 1108, 958, 1178);
        g.setColour (juce::Colour (0xff24163a));
        g.fillRoundedRectangle (box, S (18));
        g.setColour (juce::Colour (0x88c8a0ff));
        g.drawRoundedRectangle (box.reduced (S (1)), S (18), S (2));
        g.setColour (juce::Colour (0x40c8a0ff));
        for (float x : { 500.0f, 740.0f }) g.drawVerticalLine ((int) img (x, 0).x, img (0, 1124).y, img (0, 1162).y);
        const char* subs[] { "Vocal  \xe2\x80\xa2  Fast & Punchy", "Vocal  \xe2\x80\xa2  Smooth & Even", "Vocal  \xe2\x80\xa2  Natural & Open" };
        g.setColour (juce::Colour (0xffe6d2ff));
        g.setFont (look::font (S (27), 500));
        g.drawText (juce::String::fromUTF8 (subs[juce::jlimit (0, 2, (int) std::lround (proc.value (pVoxMode)))]),
                    rect (450, 380, 808, 420), juce::Justification::centred);
    };
}

void FacadeView::addFlatKnob (int param, juce::Point<float> c, float r, const char* label)
{
    auto* pr = proc.param (param);
    Knob k { param, c, r + 4, 225, 270,
             [pr] (float p) { return pr->convertFrom0to1 (p); },
             [pr] (float v) { return pr->convertTo0to1 (v); }, Style::Flat };
    k.p0 = r * 0.35f; k.p1 = r * 0.78f; k.pw = 2.5f; k.ringR = r + 3; k.label = label;
    knobs.push_back (std::move (k));
}

void FacadeView::addFlatButtons (int param, juce::Rectangle<float> area, const juce::StringArray& texts, const std::vector<float>& values)
{
    const float w = (area.getWidth() - 3.0f * (float) (texts.size() - 1)) / (float) texts.size();
    for (int i = 0; i < texts.size(); ++i)
        buttons.push_back ({ rf (area.getX() + (float) i * (w + 3), area.getY(), w, area.getHeight()), param, values[(size_t) i], false, texts[i] });
}

void FacadeView::buildStrip (float y)
{
    {
        Button h { rf (0, y, (float) logicalWidth, (float) handleH), -1, 0, false, "" };
        h.action = 3;
        buttons.push_back (h);
    }
    graphBox = inMeter = outMeter = {};
    dividers.clear();
    if (! proc.stripOpen) return;
    const float t = y + (float) handleH;
    auto caption = [&] (float x, float w, const char* s) { captions.push_back ({ rf (x, t + 8, w, 14), juce::String::fromUTF8 (s) }); };

    // sections de gauche à droite ; ce que la façade montre déjà n'est pas répété
    struct Section { float w; std::function<void (float)> build; };
    std::vector<Section> sec;
    if (! faceTrims)
        sec.push_back ({ 112, [&] (float x) {
            caption (x, 106, "INPUT GAIN");
            addFlatKnob (pTrimIn, { x + 40, t + 92 }, 20, "");
            inMeter = rf (x + 72, t + 30, 22, 108);
        } });
    const bool mixOnFace = std::any_of (knobs.begin(), knobs.end(), [] (const Knob& k) { return k.param == pMix; });
    if (! mixOnFace)
        sec.push_back ({ 96, [&] (float x) { caption (x, 96, "MIX"); addFlatKnob (pMix, { x + 48, t + 92 }, 22, ""); } });
    if (model == Model::Opto2A)
    {
        sec.push_back ({ 110, [&] (float x) { caption (x, 110, "EMPHASIS (R37)"); addFlatKnob (pEmphasis, { x + 55, t + 92 }, 22, ""); } });
    }
    if (model == Model::RCVox)
        sec.push_back ({ 300, [&] (float x) {
            caption (x, 300, "GATE  /  DE-ESSER  /  AIR");
            addFlatKnob (pGate, { x + 40, t + 92 }, 20, "GATE");
            buttons.push_back ({ rf (x + 84, t + 32, 66, 24), pDeEss, 1, true, "DE-ESS" });
            addFlatKnob (pDeEssFreq, { x + 160, t + 98 }, 18, "FREQ");
            addFlatKnob (pAir, { x + 250, t + 92 }, 20, "AIR");
        } });
    if (model == Model::RCRen)
        sec.push_back ({ 226, [&] (float x) {
            caption (x, 150, "BEHAVIOR  /  CHARACTER");
            addFlatButtons (pBehavior, rf (x + 10, t + 34, 140, 24), { "ELECTRO", "OPTO" }, { 0, 1 });
            addFlatButtons (pCharacter, rf (x + 10, t + 72, 140, 24), { "WARM", "SMOOTH" }, { 0, 1 });
            addFlatKnob (pKnee, { x + 188, t + 84 }, 20, "KNEE");
        } });
    if (model == Model::ZenerX)
        sec.push_back ({ 130, [&] (float x) {
            caption (x, 130, "COMP");
            addFlatButtons (pZenerMode, rf (x + 10, t + 32, 110, 24), { "1 (LENT)", "2" }, { 0, 1 });
        } });
    if (model == Model::N3309)
        sec.push_back ({ 150, [&] (float x) {
            caption (x, 150, "LIMIT LEVEL  /  ATTACK");
            addFlatKnob (pLimLevel, { x + 44, t + 98 }, 20, "LEVEL");
            buttons.push_back ({ rf (x + 88, t + 86, 54, 24), pSlowAttack, 1, true, "SLOW" });
        } });
    if (model == Model::ShadowMaster)
        sec.push_back ({ 110, [&] (float x) { caption (x, 110, "OPTICAL"); addFlatKnob (pOptThr, { x + 55, t + 92 }, 22, ""); } });
    if (model == Model::VariMuV)
        sec.push_back ({ 96, [&] (float x) {
            caption (x, 96, "HP SC 100 Hz");
            buttons.push_back ({ rf (x + 20, t + 32, 56, 24), pHfRolloff, 1, true, "ON" });
        } });
    if (model == Model::BusCompG)
        sec.push_back ({ 96, [&] (float x) {
            caption (x, 96, "AUTO GAIN");
            buttons.push_back ({ rf (x + 20, t + 32, 56, 24), pAutoGain, 1, true, "ON" });
        } });
    if (model == Model::Opto3A)
        sec.push_back ({ 150, [&] (float x) {
            caption (x, 150, "EMPHASIS  /  HF ROLLOFF");
            addFlatKnob (pEmphasis, { x + 44, t + 98 }, 20, "AMOUNT");
            buttons.push_back ({ rf (x + 88, t + 86, 52, 24), pHfRolloff, 1, true, "ROLLOFF" });
        } });
    sec.push_back ({ 140, [&] (float x) {
        caption (x, 140, "LIMITER");
        buttons.push_back ({ rf (x + 12, t + 32, 56, 24), pLimOn, 1, true, "ON" });
        addFlatKnob (pLimCeil, { x + 96, t + 98 }, 20, "THRESHOLD");
    } });
    sec.push_back ({ 176, [&] (float x) {
        caption (x, 176, "DISTORTION");
        addFlatButtons (pDist, rf (x + 12, t + 32, 152, 24), { "OFF", "SOFT", "HARD", "CLIP" }, { 0, 1, 2, 3 });
    } });
    sec.push_back ({ 282, [&] (float x) {
        caption (x, 282, "SIDE CHAIN");
        addFlatButtons (pScExt, rf (x + 12, t + 32, 122, 24), { "INTERNE", "EXTERNE" }, { 0, 1 });
        addFlatButtons (pScFilt, rf (x + 140, t + 32, 130, 24), { "OFF", "HP", "LP", "BP" }, { 0, 1, 2, 3 });
        addFlatKnob (pScFreq, { x + 46, t + 104 }, 18, "FREQUENCY");
        addFlatKnob (pScHpf, { x + 118, t + 104 }, 18, "HPF");
        if (usesLink (model)) addFlatKnob (pLink, { x + 184, t + 104 }, 18, "LINK");
        buttons.push_back ({ rf (x + 214, t + 92, 56, 24), pScListen, 1, true, "LISTEN" });
    } });
    float used = 0;
    for (auto& q : sec) used += q.w;
    const float outW = faceTrims ? 0.0f : 110.0f;
    const float graphW = (float) logicalWidth - used - outW;
    if (graphW < 120.0f && ! sec.empty())
    {
        // pas la place pour la courbe : la largeur restante va au side chain (dernière section ajoutée)
        sec.back().w += graphW;
    }
    else
    sec.push_back ({ graphW, [&, graphW] (float x) {
        caption (x, graphW, "GRAPH");
        const float gw = juce::jmin (180.0f, graphW - 16);
        graphBox = rf (x + (graphW - gw) / 2, t + 26, gw, 116);
    } });
    if (! faceTrims)
        sec.push_back ({ outW, [&] (float x) {
            caption (x, 106, "OUTPUT GAIN");
            outMeter = rf (x + 16, t + 30, 22, 108);
            addFlatKnob (pTrimOut, { x + 70, t + 92 }, 20, "");
        } });

    float x = 0;
    for (size_t i = 0; i < sec.size(); ++i)
    {
        if (i > 0) dividers.push_back (x);
        sec[i].build (x);
        x += sec[i].w;
    }
}

// ================= Valeurs =================

float FacadeView::posOf (const Knob& k) const
{
    return juce::jlimit (0.0f, 1.0f, k.customPos ? k.customPos() : k.toPos (proc.value (k.param)));
}

void FacadeView::setPos (const Knob& k, float pos)
{
    if (k.customSet) { k.customSet (juce::jlimit (0.0f, 1.0f, pos)); return; }
    if (auto* pr = proc.param (k.param))
        pr->setValueNotifyingHost (pr->convertTo0to1 (k.toVal (juce::jlimit (0.0f, 1.0f, pos))));
}

juce::String FacadeView::textOf (int p) const
{
    const Values v = proc.values();
    if (model == Model::RCVox)
    {
        if (p == pThreshold) return "Compress " + juce::String (juce::roundToInt (-v[p] / 36.0f * 100.0f)) + " %  (" + juce::String (v[p], 1) + " dB)";
        if (p == pOutput) return "Gain " + juce::String (v[p] >= 0.05f ? "+" : "") + juce::String (v[p], 1) + " dB";
        if (p == pMix) return "Mix " + juce::String (juce::roundToInt (v[p])) + " %";
    }
    if (model == Model::RCRen)
    {
        if (p == pRatio) return juce::String (v[p], 1) + " : 1";
        if (p == pAttack) return v[p] < 1.0f ? juce::String (v[p], 2) + " ms" : juce::String (v[p], 1) + " ms";
        if (p == pRelease) return v[p] >= 1000.0f ? juce::String (v[p] / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v[p])) + " ms";
        if (p == pThreshold || p == pOutput) return (v[p] >= 0.05f ? "+" : "") + juce::String (v[p], 1) + " dB";
    }
    if (model == Model::ProCX)
    {
        if (p == pRatio) return v[p] >= 39.5f ? juce::String::fromUTF8 ("\xe2\x88\x9e : 1") : juce::String (v[p], 2) + " : 1";
        if (p == pAttack) return v[p] < 1.0f ? juce::String (v[p], 2) + " ms" : juce::String (v[p], 1) + " ms";
        if (p == pRelease) return v[p] >= 1000.0f ? juce::String (v[p] / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v[p])) + " ms";
        if (p == pThreshold || p == pOutput) return (v[p] >= 0.05f ? "+" : "") + juce::String (v[p], 1) + " dB";
    }
    if (model == Model::ZenerX)
    {
        const Eff e = interpret (model, v);
        if (p == pZxRatio) return v.choice (pZenerMode) == 2 ? juce::String ("LIMIT 20 : 1") : juce::String (v[p], 1) + " : 1";
        if (p == pAttack) return juce::String (juce::roundToInt (e.attackMs)) + " ms";
        if (p == pRelease) return e.releaseMs >= 1000.0f ? juce::String (e.releaseMs / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (e.releaseMs)) + " ms";
        if (p == pThd) return v[p] < 0.5f ? juce::String ("THD off") : "THD " + juce::String (juce::roundToInt (v[p] / 2.0f));
        if (p == pThreshold || p == pOutput) return (v[p] >= 0.05f ? "+" : "") + juce::String (v[p], 1) + " dB";
        if (p == pKnee) return juce::String (e.kneeDb, 1) + " dB";
    }
    if (model == Model::N3309)
    {
        const Eff e = interpret (model, v);
        if (p == pN33Attack) return juce::String (e.attackMs, 1) + " ms";
        if (p == pRelease) return v.on (pAutoRelease) ? juce::String ("AUTO") : juce::String (e.releaseMs / 1000.0f, e.releaseMs < 1000 ? 2 : 1) + " s";
        if (p == pThreshold || p == pOutput) return (v[p] >= 0.05f ? "+" : "") + juce::String (v[p], 1) + " dB";
    }
    if (model == Model::ShadowMaster && p != pXfmr)
    {
        const Eff e = interpret (model, v);
        auto ms = [] (float t) { return t >= 1.0f ? juce::String (t, t < 10 ? 1 : 0) + " ms" : juce::String (t, 2) + " ms"; };
        if (p == pThreshold || p == pOutput) return (v[p] >= 0.05f ? "+" : "") + juce::String (v[p], 1) + " dB";
        if (p == pRatio) return juce::String (e.stage2Ratio, 1) + " : 1";
        if (p == pAttack) return ms (e.stage2AttackMs);
        if (p == pRelease) return v.on (pAutoRelease) ? juce::String ("AUTO") : juce::String (juce::roundToInt (e.stage2ReleaseMs)) + " ms";
    }
    if (model == Model::ShadowMaster && p == pXfmr)
    {
        const char* n[] { "NICKEL", "IRON", "STEEL" };
        return n[juce::jlimit (0, 2, (int) std::lround (v[p]))];
    }
    if (model == Model::VariMuV)
    {
        if (p == pVmRatio) return juce::String (v[p], 1) + " : 1";
        if (p == pVmAttack) return juce::String (v[p], 1) + " ms";
        if (p == pVmRelease) return v[p] >= 1000.0f ? juce::String (v[p] / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v[p])) + " ms";
        if (p == pOutput || p == pThreshold) return (v[p] >= 0.05f ? "+" : "") + juce::String (v[p], 1) + " dB";
    }
    if (model == Model::Fair670)
    {
        const Eff e = interpret (model, v);
        if (p == pFairRatio) return juce::String (v[p], v[p] < 10 ? 1 : 0) + " : 1";
        if (p == pFairAttTc) return juce::String ("Attack ") + juce::String (e.attackMs, 1) + " ms";
        if (p == pTimeConst)
        {
            const int tc = (int) std::lround (v[p]);
            return "Time constant " + juce::String (tc) + juce::String::fromUTF8 ("  ·  release ")
                 + (tc >= 5 ? juce::String ("auto") : juce::String (e.releaseMs / 1000.0f, 1) + " s");
        }
        if (p == pInput || p == pOutput) return (v[p] >= 0.05f ? "+" : "") + juce::String (v[p], 1) + " dB";
    }
    if (model == Model::PressorX && p == pThreshold)
    {
        const float in = -18.0f - v[pThreshold];
        return "Input " + juce::String (in >= 0.05f ? "+" : "") + juce::String (in, 1) + juce::String::fromUTF8 (" dB  ·  seuil ")
             + SimpleView::valueText (model, v, pThreshold);
    }
    if (model == Model::Opto2A && p == pThreshold)
        return "Peak reduction " + juce::String (juce::roundToInt (-v[pThreshold] / 0.6f)) + juce::String::fromUTF8 ("  ·  seuil ")
             + SimpleView::valueText (model, v, pThreshold);
    if (model == Model::Opto2A && p == pOutput)
        return "Gain " + juce::String (juce::roundToInt ((v[pOutput] + 40.0f) / 0.8f)) + juce::String::fromUTF8 ("  ·  ")
             + SimpleView::valueText (model, v, pOutput);
    if (p == pDbxAttack) return juce::String (v[p], v[p] < 10.0f ? 1 : 0) + " ms";
    if (p == pDbxRelease) return juce::String (juce::roundToInt (v[p])) + " ms";
    if (model == Model::DB160X && p == pRatio)
    {
        if (v[p] > 30.0f) return juce::String::fromUTF8 ("INFINITY+");
        if (v[p] > 20.0f) return juce::String::fromUTF8 ("\xe2\x88\x9e : 1");
        return juce::String (v[p], 1) + " : 1";
    }
    if (model == Model::DB160X && p == pOutput) return (v[p] >= 0.05f ? "+" : "") + juce::String (v[p], 1) + " dB";
    if (model == Model::BusCompG && p == pScHpf)
        return v[p] < 10.0f ? "SC filter off (" + juce::String (juce::roundToInt (scLastHz)) + " Hz)" : juce::String (juce::roundToInt (v[p])) + " Hz";
    if (model == Model::TubeOneB)
    {
        const Eff e = interpret (model, v);
        if (p == pRelease)
        {
            if (v.choice (pArSelect) == 2) return juce::String::fromUTF8 ("AUTO");
            return juce::String (e.releaseSlowMs / 1000.0f, 2) + " s";
        }
        if (p == pScHpf) return v[p] < 10.0f ? juce::String ("OFF") : juce::String (juce::roundToInt (v[p])) + " Hz";
        if (p == pKnee) return juce::String (e.kneeDb, 1) + " dB";
        if (p == pOutput) return (v[p] >= 0.05f ? "+" : "") + juce::String (v[p], 1) + " dB";
    }
    if (p == pOptAttack) return juce::String (v[p], v[p] < 10.0f ? 1 : 0) + " ms";
    if (p == pOptRelease) return juce::String (v[p], 2) + " s";
    if (p == pOptRatio)
    {
        if (v.on (pLimit)) return juce::String::fromUTF8 ("LIMIT (vers 50:1)");
        return v[p] >= 39.5f ? juce::String::fromUTF8 ("\xe2\x88\x9e : 1") : juce::String (v[p], v[p] < 10 ? 1 : 0) + " : 1";
    }
    if (model == Model::Opto3A && p == pThreshold)
        return "Peak reduction " + juce::String (juce::roundToInt (-v[pThreshold] / 0.6f)) + juce::String::fromUTF8 ("  ·  seuil ")
             + SimpleView::valueText (model, v, pThreshold);
    if (model == Model::FET76 && p == pThreshold)
        return "Input " + juce::String (juce::roundToInt (-v[pThreshold])) + juce::String::fromUTF8 ("  ·  seuil ")
             + SimpleView::valueText (model, v, pThreshold);
    if (p == pTrimIn || p == pTrimOut || p == pLimCeil)
    {
        const float d = v[p];
        return (d > 0.05f ? "+" : "") + juce::String (d, 1) + " dB";
    }
    return SimpleView::valueText (model, v, p);
}

bool FacadeView::lit (const Button& b) const
{
    switch (b.action)
    {
        case 1: return (int) model == (int) b.value;
        case 2: return proc.vuMode == (int) b.value;
        case 3: return proc.stripOpen;
        case 7: return proc.value (pEmphasis) > 0.5f;
        case 8: return proc.value (pArSelect) > 0.5f;
        case 9: return proc.value (pScHpf) >= 10.0f;
        case 10: return b.value > 6.0f ? proc.value (pKnee) >= 9.0f : proc.value (pKnee) <= 3.0f;
        case 11: return proc.value (pLink) >= 50.0f;
        case 12: return b.value > 6.0f ? proc.value (pKnee) >= 6.0f : proc.value (pKnee) < 6.0f;
        case 13: return proc.value (pRatio) > 30.0f;
        case 14:
        {
            const float r = proc.value (pRatio);
            if (r > 25.0f) return b.value > 25.0f;
            if (b.value > 25.0f) return false;
            const float steps[] { 1, 2, 3, 4, 6, 10, 20 };
            float best = 1;
            for (float st : steps) if (std::abs (std::log (r / st)) < std::abs (std::log (r / best))) best = st;
            return best == b.value;
        }
        case 15: return proc.value (pDetector) > 0.5f && proc.value (pDetector) < 1.5f;
        case 18: return proc.vuMode == 2;
        case 21: return proc.graphView == (b.value > 0.5f);
        case 24: return proc.pcTab == (int) b.value;
        case 25: { const float k = proc.value (pKnee); return b.value > 9 ? k >= 9.0f : b.value > 3 ? (k > 3.0f && k < 9.0f) : k <= 3.0f; }
        case 26: return (int) std::lround (proc.value (pProMode)) == 6 ? proc.value (pAutoRelease) >= 0.5f : proc.value (pPcAutoRel) >= 0.5f;
        case 27: return false;
        case 22: return b.value > 1.5f ? proc.value (pZenerMode) > 1.5f : proc.value (pZenerMode) < 1.5f;
        case 19: return proc.value (pOptThr) >= 0.5f;
        case 20: return proc.value (pOptThr) >= 0.5f && proc.value (pSmDiscrete) >= 0.5f;
        case 16: return std::abs (proc.value (pThd) - b.value) < 0.8f;
        case 4:
        {
            if (proc.value (pFetAll) >= 0.5f) return true;
            const float r = proc.value (pRatio);
            const float steps[] { 4, 8, 12, 20 };
            float best = 4;
            for (float s : steps) if (std::abs (std::log (r / s)) < std::abs (std::log (r / best))) best = s;
            return best == b.value;
        }
        default: break;
    }
    const float v = proc.value (b.param);
    if (b.toggle) return v >= 0.5f;
    return std::lround (v) == std::lround (b.value);
}

// ================= Souris =================

int FacadeView::knobAt (juce::Point<float> p) const
{
    for (size_t i = 0; i < knobs.size(); ++i)
        if (p.getDistanceFrom (knobs[i].c) <= knobs[i].r) return (int) i;
    return -1;
}

int FacadeView::buttonAt (juce::Point<float> p) const
{
    for (size_t i = 0; i < buttons.size(); ++i)
        if (buttons[i].r.contains (p)) return (int) i;
    return -1;
}

void FacadeView::mouseDown (const juce::MouseEvent& e)
{
    if (const int k = knobAt (e.position); k >= 0)
    {
        dragKnob = k;
        dragPos = posOf (knobs[(size_t) k]);
        lastY = e.position.y;
        if (auto* pr = proc.param (knobs[(size_t) k].param)) pr->beginChangeGesture();
        repaint();
        return;
    }
    const int i = buttonAt (e.position);
    if (i < 0) return;
    const Button b = buttons[(size_t) i];
    switch (b.action)
    {
        case 1: proc.setModel ((Model) (int) b.value); return;   // l'éditeur reconstruit la vue
        case 2: proc.vuMode = (int) b.value; break;
        case 3:
            proc.stripOpen = ! proc.stripOpen;
            rebuild();
            if (onSizeChange) onSizeChange();
            return;
        case 6: proc.vuMode = (proc.vuMode + 1) % 3; break;
        case 10:   // KNEE : SOFT / HARD ; un second appui revient au genou moyen
        {
            const bool isLit = b.value > 6.0f ? proc.value (pKnee) >= 9.0f : proc.value (pKnee) <= 3.0f;
            proc.setValue (pKnee, isLit ? 6.0f : b.value);
            break;
        }
        case 12: proc.setValue (pKnee, b.value); break;
        case 14: proc.setValue (pRatio, b.value); break;
        case 21: proc.graphView = b.value > 0.5f; break;
        case 23:   // STYLE : menu des 8 styles
        {
            juce::PopupMenu m;
            const char* styles[] { "Clean", "Classic", "Bus", "Punch", "Opto", "Vocal", "Mastering", "Pumping" };
            const int cur = (int) std::lround (proc.value (pProMode));
            for (int k = 0; k < 8; ++k) m.addItem (k + 1, styles[k], true, k == cur);
            juce::Component::SafePointer<FacadeView> self (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (b.r.toNearestInt())),
                             [self] (int r) { if (r > 0 && self != nullptr) { self->proc.setValue (pProMode, (float) (r - 1)); self->rebuild(); } });
            return;
        }
        case 24: proc.pcTab = (int) b.value; rebuild(); return;
        case 25: proc.setValue (pKnee, b.value); break;
        case 26:   // AUTO RELEASE : en Mastering, le réglage d'origine (auto release du style) ; sinon celui de la façade
            if ((int) std::lround (proc.value (pProMode)) == 6) proc.setValue (pAutoRelease, proc.value (pAutoRelease) >= 0.5f ? 0.0f : 1.0f);
            else proc.setValue (pPcAutoRel, proc.value (pPcAutoRel) >= 0.5f ? 0.0f : 1.0f);
            break;
        case 27: break;   // LOOKAHEAD : pas encore disponible
        case 22:   // MODE : COMP garde Comp 2 s'il était choisi ; LIMIT
            if (b.value > 1.5f) proc.setValue (pZenerMode, 2.0f);
            else if (proc.value (pZenerMode) > 1.5f) proc.setValue (pZenerMode, 0.0f);
            break;
        case 19:   // OPTICAL : coupe l'étage optique en gardant son seuil
            if (proc.value (pOptThr) >= 0.5f) { lastOptThr = proc.value (pOptThr); proc.setValue (pOptThr, 0.0f); }
            else proc.setValue (pOptThr, lastOptThr);
            break;
        case 20:   // DUAL-STAGE : les deux étages, ou le seul étage discret
        {
            const bool both = proc.value (pOptThr) >= 0.5f && proc.value (pSmDiscrete) >= 0.5f;
            if (both) { lastOptThr = proc.value (pOptThr); proc.setValue (pOptThr, 0.0f); }
            else { if (proc.value (pOptThr) < 0.5f) proc.setValue (pOptThr, lastOptThr); proc.setValue (pSmDiscrete, 1.0f); }
            break;
        }
        case 17: proc.setValue (pTimeConst, proc.value (pTimeConst) >= 4.5f ? 4.0f : 5.0f); break;
        case 18: proc.vuMode = proc.vuMode == 2 ? 0 : 2; break;
        case 15: proc.setValue (pDetector, proc.value (pDetector) > 0.5f && proc.value (pDetector) < 1.5f ? 0.0f : 1.0f); break;
        case 16: proc.setValue (pThd, b.value); break;
        case 13: proc.setValue (pRatio, proc.value (pRatio) > 30.0f ? 25.0f : 40.0f); break;
        case 11: proc.setValue (pLink, proc.value (pLink) >= 50.0f ? 0.0f : 100.0f); break;
        case 9:
            if (proc.value (pScHpf) >= 10.0f) { scLastHz = proc.value (pScHpf); proc.setValue (pScHpf, 0.0f); }
            else proc.setValue (pScHpf, scLastHz);
            break;
        case 8: proc.setValue (pArSelect, proc.value (pArSelect) < 0.5f ? 1.0f : 0.0f); break;
        case 7:
        {
            const float e = proc.value (pEmphasis);
            if (e > 0.5f) { lastEmph = e; proc.setValue (pEmphasis, 0.0f); }
            else proc.setValue (pEmphasis, lastEmph);
            break;
        }
        case 4:
            proc.setValue (pRatio, b.value);
            proc.setValue (pFetAll, 0.0f);   // comme sur l'original : une touche de ratio relâche les autres
            break;
        default:
            if (b.toggle) proc.setValue (b.param, proc.value (b.param) >= 0.5f ? 0.0f : 1.0f);
            else proc.setValue (b.param, b.value);
            break;
    }
    repaint();
}

void FacadeView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragKnob < 0) return;
    const float dy = e.position.y - lastY;
    lastY = e.position.y;
    dragPos = juce::jlimit (0.0f, 1.0f, dragPos - dy / (e.mods.isShiftDown() ? 900.0f : 220.0f));
    setPos (knobs[(size_t) dragKnob], dragPos);
    repaint();
}

void FacadeView::mouseUp (const juce::MouseEvent&)
{
    if (dragKnob >= 0)
        if (auto* pr = proc.param (knobs[(size_t) dragKnob].param)) pr->endChangeGesture();
    dragKnob = -1;
    repaint();
}

void FacadeView::mouseDoubleClick (const juce::MouseEvent& e)
{
    // double-clic : valeur par défaut
    if (const int k = knobAt (e.position); k >= 0)
        if (auto* pr = proc.param (knobs[(size_t) k].param))
        {
            pr->beginChangeGesture();
            pr->setValueNotifyingHost (pr->getDefaultValue());
            pr->endChangeGesture();
            repaint();
        }
}

void FacadeView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (const int k = knobAt (e.position); k >= 0)
    {
        const auto& kn = knobs[(size_t) k];
        if (auto* pr = proc.param (kn.param))
        {
            pr->beginChangeGesture();
            setPos (kn, posOf (kn) + w.deltaY * (e.mods.isShiftDown() ? 0.01f : 0.05f));
            pr->endChangeGesture();
        }
        repaint();
    }
}

void FacadeView::mouseMove (const juce::MouseEvent& e)
{
    const int k = knobAt (e.position), b = k >= 0 ? -1 : buttonAt (e.position);
    if (k != hoverKnob || b != hoverButton) { hoverKnob = k; hoverButton = b; repaint(); }
    setMouseCursor (k >= 0 ? juce::MouseCursor::UpDownResizeCursor
                           : b >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void FacadeView::mouseExit (const juce::MouseEvent&)
{
    if (hoverKnob != -1 || hoverButton != -1) { hoverKnob = hoverButton = -1; repaint(); }
}

// ================= Mesures =================

void FacadeView::timerCallback()
{
    auto follow = [] (float& cur, float target, float fall) { cur = target > cur ? target : juce::jmax (target, cur - fall); };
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

    // aiguille : réduction de gain, ou niveau d'entrée / de sortie (0 VU = −18 dBFS)
    float target = grLvl;
    if (proc.vuMode == 1) target = juce::jmax (proc.inDb[0].load(), proc.inDb[1].load()) + trim + 18.0f;
    if (proc.vuMode == 2) target = juce::jmax (proc.outDb[0].load(), proc.outDb[1].load()) + 18.0f;
    vuDb += 0.3f * (juce::jmax (-40.0f, target) - vuDb);
    for (int c = 0; c < 2; ++c)
    {
        float t = proc.grDb[c].load();
        if (proc.vuMode == 1) t = proc.inDb[c].load() + trim + 18.0f;
        if (proc.vuMode == 2) t = proc.outDb[c].load() + 18.0f;
        vuDbCh[c] += 0.3f * (juce::jmax (-40.0f, t) - vuDbCh[c]);
    }
    repaint();
}

// ================= Dessin =================

void FacadeView::paintKnob (juce::Graphics& g, const Knob& k, bool hot)
{
    const float pos = posOf (k);
    const float a = rad (k.a0 + k.sweep * pos);

    if (k.style == Style::FetRing || k.style == Style::Flat)
    {
        if (k.style == Style::Flat)
        {
            g.setColour (col::cap);
            g.fillEllipse (k.c.x - k.ringR + 4, k.c.y - k.ringR + 4, 2 * (k.ringR - 4), 2 * (k.ringR - 4));
            g.setColour (juce::Colour (0xff3a3632));
            g.drawEllipse (k.c.x - k.ringR + 4, k.c.y - k.ringR + 4, 2 * (k.ringR - 4), 2 * (k.ringR - 4), 1.2f);
        }
        // l'anneau : une piste opaque recouvre l'arc imprimé sur l'image, puis la valeur en orange
        const float w = k.style == Style::Flat ? 3.0f : S (k.glow ? 12.0f : 7.0f);
        juce::Path track, val;
        track.addCentredArc (k.c.x, k.c.y, k.ringR, k.ringR, 0, rad (k.a0), rad (k.a0 + k.sweep), true);
        g.setColour (k.trackCol.getAlpha() > 0 ? k.trackCol : col::track);
        g.strokePath (track, juce::PathStrokeType (w + (k.style == Style::Flat ? 0 : 2.0f), juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        if (pos > 0.002f)
        {
            val.addCentredArc (k.c.x, k.c.y, k.ringR, k.ringR, 0, rad (k.a0), a, true);
            if (k.glow)
            {
                g.setColour (k.ringCol.withAlpha (0.35f));
                g.strokePath (val, juce::PathStrokeType (w * 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour (k.ringCol.getAlpha() > 0 ? k.ringCol : col::amber);
            g.strokePath (val, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        }
    }

    if (k.style == Style::Chicken)
    {
        // tête de poulet : coin sombre (pointe et queue), trait crème sur le dessus
        const auto tip = k.c.getPointOnCircumference (k.p1, a), tail = k.c.getPointOnCircumference (k.p1 * 0.6f, a + juce::MathConstants<float>::pi);
        const auto sL = k.c.getPointOnCircumference (k.p1 * 0.30f, a - juce::MathConstants<float>::halfPi);
        const auto sR = k.c.getPointOnCircumference (k.p1 * 0.30f, a + juce::MathConstants<float>::halfPi);
        juce::Path w;
        w.startNewSubPath (tip);
        w.quadraticTo (sR.translated ((tip.x - tail.x) * 0.05f, (tip.y - tail.y) * 0.05f), tail);
        w.quadraticTo (sL, tip);
        w.closeSubPath();
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillPath (w, juce::AffineTransform::translation (S (3), S (4)));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3632), sL.x, sL.y, juce::Colour (0xff0e0d0c), sR.x, sR.y, false));
        g.fillPath (w);
        g.setColour (juce::Colour (0xff6a5a40));
        g.strokePath (w, juce::PathStrokeType (S (1.2f)));
        juce::Path l;
        l.startNewSubPath (k.c.getPointOnCircumference (k.p0, a));
        l.lineTo (k.c.getPointOnCircumference (k.p1 - S (3), a));
        g.setColour (hot ? col::cream.brighter (0.2f) : col::cream);
        g.strokePath (l, juce::PathStrokeType (k.pw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (k.style == Style::Silver)
    {
        // chapeau argent : trait sombre ; jupe : trait blanc
        juce::Path d;
        d.startNewSubPath (k.c.getPointOnCircumference (k.p0, a));
        d.lineTo (k.c.getPointOnCircumference (k.p1, a));
        g.setColour (juce::Colour (hot ? 0xff2a2a2a : 0xff121212));
        g.strokePath (d, juce::PathStrokeType (k.pw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (k.t1 > 0)
        {
            juce::Path t;
            t.startNewSubPath (k.c.getPointOnCircumference (k.t0, a));
            t.lineTo (k.c.getPointOnCircumference (k.t1, a));
            g.setColour (juce::Colour (0xfff2f0ea));
            g.strokePath (t, juce::PathStrokeType (k.pw * 0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        }
    }
    else
    {
    // pointeur crème, avec une ombre légère
    const auto p0 = k.c.getPointOnCircumference (k.p0, a), p1 = k.c.getPointOnCircumference (k.p1, a);
    if (k.darkPointer)
    {
        juce::Path d;
        d.startNewSubPath (p0);
        d.lineTo (p1);
        g.setColour (juce::Colour (hot ? 0xff2a2a2a : 0xff121212));
        g.strokePath (d, juce::PathStrokeType (k.pw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
    if (k.style != Style::Flat)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawLine ({ p0.translated (1.2f, 1.6f), p1.translated (1.2f, 1.6f) }, k.pw);
    }
    juce::Path ptr;
    ptr.startNewSubPath (p0);
    ptr.lineTo (p1);
    g.setColour (hot ? col::cream.brighter (0.2f) : col::cream);
    g.strokePath (ptr, juce::PathStrokeType (k.pw, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }
    }

    if (k.style == Style::Flat)
    {
        if (k.label.isNotEmpty())
        {
            g.setColour (col::label);
            g.setFont (look::font (11.0f, 700));
            g.drawText (k.label, rf (k.c.x - 50, k.c.y - k.ringR - 17, 100, 13), juce::Justification::centred);
        }
        g.setColour (col::cream);
        g.setFont (look::font (11.0f, 500));
        g.drawText (textOf (k.param), rf (k.c.x - 50, k.c.y + k.ringR + 2, 100, 13), juce::Justification::centred);
    }
    else if (! k.valueBox.isEmpty())
    {
        g.setColour (k.valueColour.getAlpha() > 0 ? k.valueColour : k.amber ? juce::Colour (0xfff2a33a) : k.whiteValue ? juce::Colour (0xfff4f2ee)
                     : k.goldValue ? juce::Colour (0xffe9cf9a) : col::cream.withAlpha (0.92f));
        g.setFont (k.amber ? look::font (S (27), 600) : (k.whiteValue || k.goldValue) ? look::font (S (26), 500) : look::inter (S (25), true));
        g.drawFittedText (textOf (k.param), k.valueBox.toNearestInt(), juce::Justification::centred, 1, 0.6f);
    }
}

void FacadeView::paintButton (juce::Graphics& g, const Button& b, bool hot)
{
    const bool on = lit (b);
    if (b.action == 3 || b.invisible) return;   // poignée du bandeau : dessinée avec le bandeau
    if (b.look != 0)
    {
        const auto r = b.r;
        const juce::Colour orange (0xfff6a623), ink (0xff2a2b2e), line (0xffc2c4c8);
        if (b.look == 1)   // interrupteur
        {
            const bool off = b.param < 0;   // LOOKAHEAD : pas encore disponible
            g.setColour (off ? juce::Colour (0xffe4e5e7) : on ? orange : juce::Colour (0xff9ea2a8));
            g.fillRoundedRectangle (r, r.getHeight() / 2);
            g.setColour (juce::Colours::black.withAlpha (0.15f));
            g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() / 2, 1.0f);
            const float d = r.getHeight() - S (6);
            const auto knob = juce::Rectangle<float> (on ? r.getRight() - S (3) - d : r.getX() + S (3), r.getY() + S (3), d, d);
            g.setColour (juce::Colours::black.withAlpha (0.2f));
            g.fillEllipse (knob.translated (0, S (1.5f)));
            g.setColour (off ? juce::Colour (0xfff4f4f5) : juce::Colours::white);
            g.fillEllipse (knob);
            return;
        }
        if (b.look == 2 || b.look == 3)   // segment (KNEE) ou onglet
        {
            g.setColour (on ? orange : (hot ? juce::Colour (0xfff7f7f8) : juce::Colour (0xffeeeff0)));
            g.fillRect (r.reduced (0.5f));
            g.setColour (line);
            g.drawRect (r, 1.0f);
            g.setColour (ink);
            g.setFont (look::font (r.getHeight() * 0.5f, on ? 700 : 600));
            g.drawText (b.text, r, juce::Justification::centred);
            return;
        }
        if (b.look == 5)   // segment violet (RC-Vox)
        {
            if (on)
            {
                const auto rr = r.reduced (S (3));
                g.setColour (juce::Colour (0x55c070ff));
                g.fillRoundedRectangle (rr.expanded (S (3)), S (16));
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb46cf0), 0, rr.getY(), juce::Colour (0xff7a2cc4), 0, rr.getBottom(), false));
                g.fillRoundedRectangle (rr, S (14));
                g.setColour (juce::Colour (0xffe8c8ff));
                g.drawRoundedRectangle (rr, S (14), S (1.5f));
            }
            g.setColour (on ? juce::Colours::white : juce::Colour (0xffe6dcef));
            g.setFont (look::font (r.getHeight() * 0.46f, on ? 700 : 500));
            g.drawText (b.text, r, juce::Justification::centred);
            return;
        }
        if (b.look == 4)   // menu déroulant
        {
            g.setColour (hot ? juce::Colour (0xfffafafa) : juce::Colour (0xfff2f3f4));
            g.fillRoundedRectangle (r, S (5));
            g.setColour (line);
            g.drawRoundedRectangle (r.reduced (0.5f), S (5), 1.0f);
            g.setColour (ink);
            g.setFont (look::font (r.getHeight() * 0.5f, 600));
            g.drawText (b.text, r.withTrimmedLeft (S (14)).withTrimmedRight (S (30)), juce::Justification::centredLeft);
            juce::Path t;
            const float cx = r.getRight() - S (20), cy = r.getCentreY();
            t.addTriangle (cx - S (6), cy - S (3), cx + S (6), cy - S (3), cx, cy + S (4));
            g.fillPath (t);
            return;
        }
    }
    if (b.spriteOff.isNotEmpty())
    {
        const auto im = look::image (on ? b.spriteOn : b.spriteOff);
        g.setOpacity (1.0f);   // l'image ne doit pas hériter de la transparence de la dernière couleur
        if (im.isValid())
            g.drawImage (im, b.r, juce::RectanglePlacement::stretchToFit);
        if (b.text.isEmpty()) return;   // inverseur : l'image suffit
        if (hot)
        {
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.fillRoundedRectangle (b.r.reduced (S (6)), S (4));
        }
        g.setColour (on ? col::ink : ((b.spriteOff.startsWith ("varimu") || b.spriteOff.startsWith ("shadow")) ? juce::Colour (0xffcfb27a) : col::ink.withAlpha (0.85f)));
        g.setFont (look::font (b.r.getHeight() * 0.42f, 700));
        if (b.text.containsChar ('\n'))
        {
            auto r = b.r.reduced (S (4));
            const auto l1 = b.text.upToFirstOccurrenceOf ("\n", false, false), l2 = b.text.fromFirstOccurrenceOf ("\n", false, false);
            g.setFont (look::font (r.getHeight() * 0.36f, 700));
            g.drawText (l1, r.removeFromTop (r.getHeight() * 0.55f), juce::Justification::centredBottom);
            g.setFont (look::font (r.getHeight() * 0.62f, 500).italicised());
            g.drawText (l2, r, juce::Justification::centredTop);
            return;
        }
        g.drawText (b.action == 9 ? juce::String (on ? "ON" : "OFF") : b.text, b.r.translated (0, -S (1)), juce::Justification::centred);
        return;
    }
    const bool tab = b.action == 1;
    g.setColour (on ? col::amber : (hot ? col::tab.brighter (0.25f) : col::tab));
    g.fillRoundedRectangle (b.r, 3.0f);
    g.setColour (on ? col::amberDark : col::tabLine);
    g.drawRoundedRectangle (b.r.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (on ? col::ink : col::cream.withAlpha (0.85f));
    g.setFont (look::font (tab ? 11.0f : 11.5f, on ? 700 : 600));
    g.drawFittedText (b.text, b.r.reduced (3, 0).toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

void FacadeView::paintVu (juce::Graphics& g)
{
    if (vu.db.empty()) return;
    auto needle = [&] (juce::Point<float> pivot, const juce::Path& clip, float db)
    {
        juce::Graphics::ScopedSaveState st (g);
        if (! clip.isEmpty()) g.reduceClipRegion (clip);
        const float a = rad (vuAngle (db));
        const auto p0 = pivot.getPointOnCircumference (vu.r0, a), p1 = pivot.getPointOnCircumference (vu.r1, a);
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.drawLine ({ p0.translated (vu.w, vu.w * 1.3f), p1.translated (vu.w, vu.w * 1.3f) }, vu.w);
        juce::Path n;
        n.startNewSubPath (p0);
        n.lineTo (p1);
        g.setColour (vu.needleCol);
        g.strokePath (n, juce::PathStrokeType (vu.w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    if (proc.graphView && ! vu.graphRect.isEmpty())
    {
        paintGraph (g, vu.graphRect);
        return;
    }
    if (vu.stereo)
    {
        needle (vu.pivot, vu.clip, vuDbCh[0]);
        needle (vu.pivot2, vu.clip2, vuDbCh[1]);
    }
    else
        needle (vu.pivot, vu.clip, vuDb);
    if (! vu.modeText.isEmpty() && ! (vu.modeTextAltOnly && proc.vuMode == 0))
    {
        const char* t[] { "GAIN REDUCTION", "INPUT", "OUTPUT" };
        g.setColour (juce::Colour (0x992a2216));
        g.setFont (look::font (S (16), 700));
        g.drawText (t[juce::jlimit (0, 2, proc.vuMode)], vu.modeText, juce::Justification::centred);
    }
    if (proc.value (pLimOn) >= 0.5f && ! vu.limText.isEmpty())
    {
        g.setColour (limLvl < -0.1f ? juce::Colour (0xffc8321e) : juce::Colour (0x802a2216));
        g.setFont (look::font (S (17), 700));
        g.drawText ("LIMIT " + juce::String (limLvl, 1), vu.limText, juce::Justification::centredRight);
    }
}

void FacadeView::paintFaceMeter (juce::Graphics& g, juce::Rectangle<float> r, const float* lvl)
{
    // mesure de la façade : fond opaque (recouvre les barres imprimées), échelle de l'image
    auto yOf = [&] (float db)
    {
        const auto& m = meterScale;
        if (db >= m.front().first) return m.front().second;
        for (size_t i = 0; i + 1 < m.size(); ++i)
            if (db >= m[i + 1].first)
                return m[i].second + (db - m[i].first) / (m[i + 1].first - m[i].first) * (m[i + 1].second - m[i].second);
        return m.back().second;
    };
    g.setColour (juce::Colour (0xff070707));
    g.fillRect (r);
    const float gap = r.getWidth() * 0.08f, w = (r.getWidth() - 3 * gap) / 2;
    for (int c = 0; c < 2; ++c)
    {
        const auto bar = juce::Rectangle<float> (r.getX() + gap + (float) c * (w + gap), r.getY(), w, r.getHeight());
        const float top = yOf (lvl[c]);
        if (meterSeg > 0)
        {
            // diodes éteintes, puis allumées, séparées par un trait sombre
            juce::Graphics::ScopedSaveState st (g);
            g.reduceClipRegion (bar.toNearestInt());
            g.setColour (juce::Colour (0xff142014));
            g.fillRect (bar);
            const float t = juce::jmax (top, bar.getY());
            if (lvl[c] > -60.0f)
            {
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff35e01a), 0, yOf (-60), juce::Colour (0xffeef01c), 0, yOf (-18), false));
                g.fillRect (bar.withTop (juce::jmax (t, yOf (-18))));
                if (t < yOf (-18)) { g.setColour (juce::Colour (0xfff2e81c)); g.fillRect (bar.withTop (juce::jmax (t, yOf (-6))).withBottom (yOf (-18))); }
                if (t < yOf (-6)) { g.setColour (juce::Colour (0xffffa01c)); g.fillRect (bar.withTop (juce::jmax (t, yOf (0))).withBottom (yOf (-6))); }
                if (t < yOf (0)) { g.setColour (juce::Colour (0xffe8321e)); g.fillRect (bar.withTop (t).withBottom (yOf (0))); }
            }
            g.setColour (juce::Colour (0xff070707));
            for (float y = bar.getBottom(); y > bar.getY(); y -= meterSeg)
                g.fillRect (bar.getX(), y - meterSeg * 0.16f, bar.getWidth(), meterSeg * 0.16f);
            continue;
        }
        if (lvl[c] <= -60.0f || top >= bar.getBottom()) continue;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2fbf1a), 0, yOf (-60), juce::Colour (0xffe8e81c), 0, yOf (-12), false));
        g.fillRect (bar.withTop (juce::jmax (top, yOf (-12))));
        if (top < yOf (-12))
        {
            g.setColour (juce::Colour (0xffe8a01c));
            g.fillRect (bar.withTop (juce::jmax (top, yOf (0))).withBottom (yOf (-12)));
        }
        if (top < yOf (0))
        {
            g.setColour (juce::Colour (0xffe0321e));
            g.fillRect (bar.withTop (top).withBottom (yOf (0)));
        }
    }
}

void FacadeView::paintLevel (juce::Graphics& g, juce::Rectangle<float> r, const float* lvl)
{
    g.setColour (col::screen);
    g.fillRoundedRectangle (r, 2.0f);
    const float w = (r.getWidth() - 6) / 2;
    for (int c = 0; c < 2; ++c)
    {
        const auto bar = rf (r.getX() + 2 + (float) c * (w + 2), r.getY() + 2, w, r.getHeight() - 4);
        const float f = juce::jlimit (0.0f, 1.0f, (lvl[c] + 60.0f) / 60.0f);
        const auto fill = bar.withTop (bar.getBottom() - bar.getHeight() * f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff56a04a), 0, bar.getBottom(), juce::Colour (0xffd8322a), 0, bar.getY(), false));
        g.fillRect (fill);
    }
}

void FacadeView::paintGraph (juce::Graphics& g, juce::Rectangle<float> r)
{
    constexpr float lo = -60.0f, hi = 0.0f;
    g.setColour (col::screen);
    g.fillRoundedRectangle (r, 3.0f);
    const auto a = r.reduced (8);
    auto X = [&] (float db) { return a.getX() + (db - lo) / (hi - lo) * a.getWidth(); };
    auto Y = [&] (float db) { return a.getBottom() - (juce::jlimit (lo, hi, db) - lo) / (hi - lo) * a.getHeight(); };
    g.setColour (juce::Colour (0xff2c2f32));
    for (float db = lo; db <= hi; db += 12.0f)
    {
        g.drawVerticalLine ((int) X (db), a.getY(), a.getBottom());
        g.drawHorizontalLine ((int) Y (db), a.getX(), a.getRight());
    }
    g.setColour (juce::Colour (0xff4a4f54));
    g.drawLine (X (lo), Y (lo), X (hi), Y (hi), 1.0f);
    Engine tmp;
    tmp.setParams (interpret (model, proc.values()));
    juce::Path curve;
    for (float db = lo; db <= hi + 0.01f; db += 0.5f)
    {
        const float o = db + tmp.staticGain (db);
        if (db == lo) curve.startNewSubPath (X (db), Y (o));
        else curve.lineTo (X (db), Y (o));
    }
    g.setColour (col::amber);
    g.strokePath (curve, juce::PathStrokeType (1.8f));
    if (dotIn > lo)
    {
        g.setColour (juce::Colours::white);
        g.fillEllipse (X (juce::jmin (dotIn, hi)) - 3, Y (dotIn + dotGr) - 3, 6, 6);
    }
}

void FacadeView::paintStrip (juce::Graphics& g)
{
    const float y = (float) (tabsH + faceHeight());
    const auto handle = rf (0, y, (float) logicalWidth, (float) handleH);
    g.setGradientFill (juce::ColourGradient (col::stripTop, 0, y, col::strip, 0, y + handleH, false));
    g.fillRect (handle);
    g.setColour (col::tabLine);
    g.drawHorizontalLine ((int) y, 0, (float) logicalWidth);
    const bool hot = hoverButton >= 0 && buttons[(size_t) hoverButton].action == 3;
    g.setColour (hot ? col::amber : col::label);
    g.setFont (look::font (12.0f, 700));
    g.drawText (juce::String::fromUTF8 (proc.stripOpen ? "RÉGLAGES COMMUNS  \xe2\x96\xb4" : "RÉGLAGES COMMUNS  \xe2\x96\xbe"),
                handle.withTrimmedLeft (14), juce::Justification::centredLeft);

    // résumé quand le bandeau est replié
    const Values v = proc.values();
    juce::StringArray bits;
    auto db = [] (float d) { return (d > 0.05f ? "+" : "") + juce::String (d, 1) + " dB"; };
    bits.add ("Input " + db (v[pTrimIn]));
    bits.add (v.on (pLimOn) ? "Limiter " + db (v[pLimCeil]) : juce::String ("Limiter off"));
    const char* dist[] { "off", "soft", "hard", "clip" };
    bits.add (juce::String ("Distortion ") + dist[juce::jlimit (0, 3, (int) std::lround (v[pDist]))]);
    bits.add (v.on (pScExt) ? juce::String ("Side chain externe") : juce::String ("Side chain interne"));
    bits.add ("Output " + db (v[pTrimOut]));
    g.setColour (col::creamDim);
    g.setFont (look::font (11.5f, 500));
    g.drawText (bits.joinIntoString (juce::String::fromUTF8 ("   ·   ")), handle.withTrimmedRight (14), juce::Justification::centredRight);

    if (! proc.stripOpen) return;
    const auto body = rf (0, y + handleH, (float) logicalWidth, (float) stripBodyH);
    g.setColour (col::strip);
    g.fillRect (body);
    g.setColour (col::tabLine);
    g.drawHorizontalLine ((int) body.getY(), 0, (float) logicalWidth);
    for (float x : dividers)
        g.drawVerticalLine ((int) x, body.getY() + 8, body.getBottom() - 8);

    g.setColour (col::label);
    g.setFont (look::font (11.5f, 700));
    for (auto& [r, t] : captions) g.drawText (t, r, juce::Justification::centred);

    if (! inMeter.isEmpty()) paintLevel (g, inMeter, inLvl);
    if (! outMeter.isEmpty()) paintLevel (g, outMeter, outLvl);
    if (! graphBox.isEmpty()) paintGraph (g, graphBox);
}

void FacadeView::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    const int fh = faceHeight();
    g.setOpacity (1.0f);
    if (bg.isValid())
        g.drawImage (bg, rf (0, (float) tabsH, (float) logicalWidth, (float) fh), juce::RectanglePlacement::stretchToFit);

    paintVu (g);
    if (faceExtra) faceExtra (g);
    if (! faceInMeter.isEmpty())
    {
        paintFaceMeter (g, faceInMeter, inLvl);
        paintFaceMeter (g, faceOutMeter, outLvl);
    }
    for (auto t : tubes)
    {
        // la lampe s'éclaire un peu plus avec le niveau de sortie
        const float k = juce::jlimit (0.0f, 1.0f, (juce::jmax (outLvl[0], outLvl[1]) + 40.0f) / 40.0f);
        const float R = S (70);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffa030).withAlpha (0.28f * k), t.x, t.y,
                                                 juce::Colour (0x00ffa030), t.x + R, t.y, true));
        g.fillEllipse (t.x - R, t.y - R * 1.4f, 2 * R, 2.8f * R);
    }
    for (auto& led : leds)
    {
        const auto& box = led.box;
        const float k = led.level();
        const bool on = k > 0.05f;
        const auto c = box.getCentre();
        if (on)
        {
            const float R = box.getWidth() * 1.3f;
            g.setGradientFill (juce::ColourGradient (led.colour.withAlpha (0.56f * k), c.x, c.y, led.colour.withAlpha (0.0f), c.x + R, c.y, true));
            g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
        }
        if (led.rim)
        {
            g.setColour (juce::Colour (0xff6b5a44));
            g.fillEllipse (box.expanded (S (2.5f)));
        }
        g.setGradientFill (juce::ColourGradient (led.colour.withMultipliedBrightness (0.42f).withMultipliedSaturation (0.8f), c.x - S (3), c.y - S (3),
                                                 led.colour.withMultipliedBrightness (0.16f), c.x + box.getWidth() * 0.5f, c.y, true));
        g.fillEllipse (box);
        if (on)
        {
            juce::Graphics::ScopedSaveState st (g);
            g.setOpacity (k);
            g.setGradientFill (juce::ColourGradient (led.colour.interpolatedWith (juce::Colours::white, 0.7f), c.x, c.y, led.colour, c.x + box.getWidth() * 0.5f, c.y, true));
            g.fillEllipse (box);
        }
    }
    {
        // médaillon de Pistache (à la place d'un réglage ou d'un logo)
        if (! logoBox.isEmpty())
        {
            const auto c = logoBox.getCentre();
            const float R = logoBox.getWidth() * 0.5f;
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a5650), c.x, c.y - R, juce::Colour (0xff141312), c.x, c.y + R, false));
            g.fillEllipse (logoBox);
            const auto inner = logoBox.reduced (R * 0.09f);
            if (auto im = look::image ("logo_beagle.png"); im.isValid())
            {
                juce::Graphics::ScopedSaveState s (g);
                juce::Path clip;
                clip.addEllipse (inner);
                g.reduceClipRegion (clip);
                const int side = im.getHeight();
                g.setOpacity (1.0f);
                g.drawImage (im, inner.getX(), inner.getY(), inner.getWidth(), inner.getHeight(),
                             (im.getWidth() - side) / 2, 0, side, side);
            }
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawEllipse (inner, 1.2f);
            g.setColour (col::creamDim);
            g.setFont (look::font (S (19), 700));
            g.drawText ("PISTACHE", logoBox.withY (logoBox.getBottom() + S (8)).withHeight (S (24)).expanded (S (20), 0),
                        juce::Justification::centred);
        }
    }

    for (size_t i = 0; i < buttons.size(); ++i) paintButton (g, buttons[i], (int) i == hoverButton);
    for (size_t i = 0; i < knobs.size(); ++i) paintKnob (g, knobs[i], (int) i == hoverKnob || (int) i == dragKnob);
    paintStrip (g);
    // les boutons rotatifs du bandeau par-dessus le fond du bandeau
    if (proc.stripOpen)
        for (size_t i = 0; i < knobs.size(); ++i)
            if (knobs[i].style == Style::Flat) paintKnob (g, knobs[i], (int) i == hoverKnob || (int) i == dragKnob);
    for (size_t i = 0; i < buttons.size(); ++i)
        if (buttons[i].r.getY() > (float) (tabsH + fh)) paintButton (g, buttons[i], (int) i == hoverButton);

    // bulle de valeur au survol ou pendant le réglage (façade)
    const int k = dragKnob >= 0 ? dragKnob : hoverKnob;
    if (k >= 0 && knobs[(size_t) k].style != Style::Flat && knobs[(size_t) k].valueBox.isEmpty())
    {
        const auto& kn = knobs[(size_t) k];
        const auto t = textOf (kn.param);
        const auto f = look::font (13.0f, 700);
        const float w = juce::GlyphArrangement::getStringWidth (f, t) + 18;
        const auto r = rf (kn.c.x - w / 2, kn.c.y - kn.r - 30, w, 22);
        g.setColour (juce::Colour (0xee0d0c0b));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (col::amber.withAlpha (0.8f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (col::cream);
        g.setFont (f);
        g.drawText (t, r, juce::Justification::centred);
    }
}

// Chènevières Comp — façade propre à un modèle (pour l'instant le FET-76)
//
//  ┌ onglets des 16 modèles (une rangée) ─────────────────────────────────┐
//  │ image de la façade, nettoyée : aiguilles, pointeurs, touches allumées │
//  │ et valeurs sont dessinés par le code, aux mêmes endroits              │
//  ├ RÉGLAGES COMMUNS ▾ (bandeau repliable) ───────────────────────────────┤
//  │ Input gain │ Limiter │ Distortion │ Side chain │ Graph │ Output gain   │
//  └───────────────────────────────────────────────────────────────────────┘
#pragma once
#include "PluginProcessor.h"

class FacadeView : public juce::Component, private juce::Timer
{
public:
    explicit FacadeView (CompProcessor&);
    ~FacadeView() override;

    static bool hasFacade (comp::Model m) { return m == comp::Model::FET76 || m == comp::Model::Opto2A || m == comp::Model::Opto3A || m == comp::Model::TubeOneB || m == comp::Model::BusCompG || m == comp::Model::A2500 || m == comp::Model::DB160X || m == comp::Model::PressorX || m == comp::Model::Fair670 || m == comp::Model::VariMuV || m == comp::Model::ShadowMaster || m == comp::Model::N3309 || m == comp::Model::ZenerX || m == comp::Model::ProCX || m == comp::Model::RCRen || m == comp::Model::RCVox; }

    void setModel (comp::Model m);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static constexpr int logicalWidth = 1086;
    static constexpr int tabsH = 30, handleH = 28, stripBodyH = 150;
    int faceHeight() const;
    int preferredHeight() const { return tabsH + faceHeight() + handleH + (proc.stripOpen ? stripBodyH : 0); }
    std::function<void()> onSizeChange;
    void settleMeters() { for (int i = 0; i < 80; ++i) timerCallback(); }

private:
    enum class Style { FetBig, FetSmall, FetRing, Flat, Silver, Chicken };
    struct Knob
    {
        int param;
        juce::Point<float> c;           // centre (coordonnées de la vue)
        float r;                        // rayon cliquable
        float a0, sweep;                // degrés, sens horaire depuis le haut
        std::function<float (float)> toVal, toPos;   // position 0…1 <-> valeur réelle
        Style style;
        float p0 = 0, p1 = 0, pw = 0, ringR = 0;      // pointeur (rayons, largeur) et anneau, en px de vue
        juce::String label;             // style Flat seulement
        juce::Rectangle<float> valueBox;// valeur affichée en permanence (vide : bulle au survol)
        bool amber = false;             // valeur en ambre, dans un afficheur (Tube-One B)
        bool whiteValue = false;        // valeur en blanc, police étroite (DB-160X)
        bool goldValue = false;         // valeur dorée (Vari-Mu V)
        bool darkPointer = false;       // FetRing : trait sombre (chapeau argent)
        juce::Colour ringCol, trackCol, valueColour;
        bool glow = false;              // anneau lumineux (RC-Vox)   // couleurs propres (transparentes : celles par défaut)
        float t0 = 0, t1 = 0;           // Silver : trait blanc sur la jupe
        std::function<float()> customPos;          // boutons qui pilotent plus d'un paramètre
        std::function<void (float)> customSet;
    };
    struct Button
    {
        juce::Rectangle<float> r;
        int param;                      // -1 : action d'affichage
        float value;
        bool toggle;
        juce::String text;
        int action = 0;                 // 1 modèle, 2 vu-mètre, 3 bandeau, 4 ratio du FET, 6 vu-mètre suivant, 7 emphasis on/off
        juce::String spriteOff, spriteOn; // vide : bouton plat
        bool invisible = false;         // zone cliquable seulement
        int look = 0;                   // 1 interrupteur, 2 segment, 3 onglet, 4 menu déroulant (Pro-CX)
    };

    void timerCallback() override;
    void rebuild();
    void buildFet76();
    void buildOpto2A();
    void buildOpto3A();
    void buildTubeOneB();
    void buildBusCompG();
    void buildA2500();
    void buildDB160X();
    void buildPressorX();
    void buildFair670();
    void buildVariMuV();
    void buildShadowMaster();
    void buildN3309();
    void buildZenerX();
    void buildProCX();
    void buildRCRen();
    void buildRCVox();
    void paintProDisplay (juce::Graphics&);
    void buildStrip (float y);
    juce::Point<float> img (float x, float y) const;   // pixel de l'image d'origine -> vue
    float S (float px) const { return px * scale; }
    void addFlatKnob (int param, juce::Point<float> c, float r, const char* label);
    void addFlatButtons (int param, juce::Rectangle<float> area, const juce::StringArray& texts, const std::vector<float>& values);
    bool lit (const Button&) const;
    float posOf (const Knob&) const;
    void setPos (const Knob&, float pos);
    int knobAt (juce::Point<float>) const;
    int buttonAt (juce::Point<float>) const;
    juce::String textOf (int param) const;
    void paintKnob (juce::Graphics&, const Knob&, bool hot);
    void paintButton (juce::Graphics&, const Button&, bool hot);
    void paintVu (juce::Graphics&);
    float vuAngle (float db) const;
    void paintFaceMeter (juce::Graphics&, juce::Rectangle<float>, const float* lvl);
    void paintStrip (juce::Graphics&);
    void paintGraph (juce::Graphics&, juce::Rectangle<float>);
    void paintLevel (juce::Graphics&, juce::Rectangle<float>, const float* lvl);

    CompProcessor& proc;
    comp::Model model = comp::Model::FET76;
    juce::Image bg;
    float scale = 1.0f, imgY0 = 219.0f;
    std::vector<Knob> knobs;
    std::vector<Button> buttons;
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> captions;
    juce::Rectangle<float> logoBox, graphBox, inMeter, outMeter;

    // vu-mètre de la façade : graduations relevées sur l'image (dB -> degrés depuis la verticale)
    struct Vu
    {
        std::vector<float> db, deg;
        juce::Point<float> pivot;
        float r0 = 0, r1 = 0, w = 3, minDeg = -60, maxDeg = 60, degPerDbOver = 6;
        juce::Path clip;
        juce::Rectangle<float> limText, modeText;
        bool cyclesModes = false;       // pas de touches METER : un clic sur le cadran change la mesure
        juce::Rectangle<float> graphRect;   // GRAPH : la courbe dessinée dans le cadran
        bool modeTextAltOnly = false;   // le cadran porte déjà « GAIN REDUCTION » : texte seulement en IN / OUT
        juce::Colour needleCol { 0xff1c1712 };
        bool stereo = false;            // deux cadrans : gauche (pivot, clip), droite (pivot2, clip2)
        juce::Point<float> pivot2;
        juce::Path clip2;
    } vu;
    bool faceTrims = false;             // gains d'entrée / sortie et leurs mesures sur la façade
    juce::Rectangle<float> faceInMeter, faceOutMeter;
    std::vector<std::pair<float, float>> meterScale;   // dB -> y (vue) des mesures de la façade
    float meterSeg = 0;                 // hauteur d'un segment des mesures à diodes (0 : barre continue)
    float scLastHz = 100.0f;
    float lastOptThr = 5.0f;            // Shadow Master : seuil de l'étage optique gardé quand on le coupe            // fréquence du filtre du sidechain gardée quand on le coupe
    struct Led { juce::Rectangle<float> box; std::function<float()> level; bool rim = true; juce::Colour colour { 0xffff8a10 }; };
    std::vector<Led> leds;
    std::vector<juce::Point<float>> tubes;   // lampes qui s'éclairent avec le niveau de sortie
    float lastEmph = 50.0f;
    std::vector<float> dividers;
    std::function<void (juce::Graphics&)> faceExtra;   // dessin propre au modèle (noms, logos)

    int hoverKnob = -1, hoverButton = -1, dragKnob = -1;
    float dragPos = 0, lastY = 0;

    float inLvl[2] { -60, -60 }, outLvl[2] { -60, -60 }, grLvl = 0, limLvl = 0, dotIn = -60, dotGr = 0, vuDb = -40, vuDbCh[2] { -40, -40 };
};

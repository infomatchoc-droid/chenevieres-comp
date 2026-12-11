// Chènevières Comp — interface unique et sobre, sur le modèle du Compressor de Logic
// (les façades des 16 modèles, PanelView, restent dans le dépôt pour plus tard)
//
//  ┌ onglets des 16 modèles ───────────────────────────────────────────────┐
//  │ INPUT │        METER / GRAPH          │ SIDE CHAIN / OUTPUT │ OUTPUT │
//  │ GAIN  │ Threshold  Ratio  Make Up  AG │ Limiter, Distortion │ GAIN   │
//  │       │ Knee   Attack   Release  Auto │ Mix  /  filtre, … │        │
//  ├ réglages propres au modèle choisi ─────────────────────────────────────┤
#pragma once
#include "PluginProcessor.h"

class SimpleView : public juce::Component, private juce::Timer
{
public:
    explicit SimpleView (CompProcessor&);
    ~SimpleView() override;
    void setModel (comp::Model m);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static constexpr int logicalWidth = 1086, logicalHeight = 536;
    int preferredHeight() const { return logicalHeight; }
    // valeur que le modèle utilise vraiment (crans, bornes, temps fixes)
    static juce::String valueText (comp::Model, const comp::Values&, int param);
    void settleMeters() { for (int i = 0; i < 80; ++i) timerCallback(); }

private:
    struct Zone
    {
        juce::Rectangle<float> r;
        int param;          // -1 : action d'affichage
        float value;
        bool toggle;
        juce::String text;
        int action = 0;     // 1 modèle, 2 vue Meter, 3 vue Graph, 4 vue Side Chain, 5 vue Output
    };
    struct Knob { int param; juce::String label; std::unique_ptr<juce::Slider> s; };

    void timerCallback() override;
    void rebuild();
    void addKnob (int param, juce::Point<float> c, float r, const char* label);
    void addButtons (int param, juce::Rectangle<float> area, const juce::StringArray& texts,
                     const std::vector<float>& values, bool vertical = false);
    void addToggle (int param, juce::Rectangle<float> r, const char* text);
    void addCaption (juce::Rectangle<float> r, const juce::String& text);
    bool zoneLit (const Zone&) const;
    void paintVu (juce::Graphics&, juce::Rectangle<float>);
    void paintGraph (juce::Graphics&, juce::Rectangle<float>);
    void paintLevel (juce::Graphics&, juce::Rectangle<float>, const float* lvl);

    CompProcessor& proc;
    comp::Model model = comp::Model::A2500;

    struct KnobLook;
    std::unique_ptr<KnobLook> knobLook;
    std::vector<Knob> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> att;
    std::vector<Zone> zones;
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> captions;
    int hover = -1;

    float inLvl[2] { -60, -60 }, outLvl[2] { -60, -60 }, grLvl = 0, limLvl = 0, dotIn = -60, dotGr = 0;
};

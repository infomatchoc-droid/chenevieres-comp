#pragma once
#include "PluginProcessor.h"
#include "SimpleView.h"
#include "FacadeView.h"
#include "TopBar.h"

// Contenu à taille fixe (1086 de large), agrandi par une transformation
class EditorContent : public juce::Component
{
public:
    explicit EditorContent (CompProcessor&, std::function<void (float)> setScale);
    void resized() override;
    void openBrowser();
    void refreshModel();
    SimpleView& getPanel() { return panel; }
    FacadeView& getFacade() { return facade; }
    void settleMeters() { if (useFacade()) facade.settleMeters(); else panel.settleMeters(); }

    static constexpr int W = SimpleView::logicalWidth;
    bool useFacade() const { return FacadeView::hasFacade (proc.model()); }
    int heightNow() const { return TopBar::logicalHeight + (useFacade() ? facade.preferredHeight() : panel.preferredHeight()); }
    std::function<void()> onSizeChange;

private:
    CompProcessor& proc;
    TopBar bar;
    SimpleView panel;   // interface façon Logic, pour les modèles qui n'ont pas encore leur façade
    FacadeView facade;  // façade propre au modèle (FET-76 pour l'instant)
    std::unique_ptr<ModelBrowser> browser;
};

class CompEditor : public juce::AudioProcessorEditor, private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    explicit CompEditor (CompProcessor&);
    ~CompEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;
    void applyScale (float s);
    float effectiveScale() const;
    void parentHierarchyChanged() override { triggerAsyncUpdate(); }   // fenêtre ouverte : l'écran réel est connu
    void moved() override;

private:
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { content.refreshModel(); applyScale (proc.uiScale); }

    CompProcessor& proc;
    EditorContent content;
    bool applying = false;
    int lastDisplayTop = -1;
};

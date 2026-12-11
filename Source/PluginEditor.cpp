#include "PluginEditor.h"

using namespace comp;

EditorContent::EditorContent (CompProcessor& p, std::function<void (float)> setScale)
    : proc (p),
      bar (p, [this] { openBrowser(); }, std::move (setScale)),
      panel (p), facade (p)
{
    addAndMakeVisible (bar);
    addChildComponent (panel);
    addChildComponent (facade);
    facade.onSizeChange = [this] { setSize (W, heightNow()); if (onSizeChange) onSizeChange(); };
    panel.setVisible (! useFacade());
    facade.setVisible (useFacade());
    setSize (W, heightNow());
}

void EditorContent::resized()
{
    auto r = getLocalBounds();
    bar.setBounds (r.removeFromTop (TopBar::logicalHeight));
    panel.setBounds (r);
    facade.setBounds (r);
    if (browser) browser->setBounds (getLocalBounds().withTrimmedTop (TopBar::logicalHeight - 4));
}

void EditorContent::openBrowser()
{
    if (browser) { browser.reset(); return; }
    juce::Component::SafePointer<EditorContent> self (this);
    browser = std::make_unique<ModelBrowser> (proc, [self] {
        juce::MessageManager::callAsync ([self] {
            if (self != nullptr) { self->browser.reset(); self->repaint(); }
        });
    });
    addAndMakeVisible (*browser);
    resized();
    browser->grabKeyboardFocus();
}

void EditorContent::refreshModel()
{
    const bool f = useFacade();
    if (f) facade.setModel (proc.model()); else panel.setModel (proc.model());
    panel.setVisible (! f);
    facade.setVisible (f);
    setSize (W, heightNow());
    bar.repaint();
    if (browser) browser->repaint();
}

CompEditor::CompEditor (CompProcessor& p)
    : AudioProcessorEditor (p), proc (p), content (p, [this] (float s) { applyScale (s); })
{
    addAndMakeVisible (content);
    content.onSizeChange = [this] { applyScale (proc.uiScale); };
    proc.apvts.addParameterListener (spec (pModel).id, this);
    applyScale (proc.uiScale);
}

CompEditor::~CompEditor()
{
    proc.apvts.removeParameterListener (spec (pModel).id, this);
}

void CompEditor::applyScale (float s)
{
    proc.uiScale = juce::jlimit (0.6f, 2.0f, s);
    const float k = effectiveScale();
    content.setTransform (juce::AffineTransform::scale (k));
    setSize (juce::roundToInt (EditorContent::W * k), juce::roundToInt ((float) content.heightNow() * k));
}

// l'échelle choisie, réduite si la fenêtre dépasserait la hauteur de l'écran (façades hautes)
float CompEditor::effectiveScale() const
{
    float k = proc.uiScale;
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* d = isShowing() ? displays.getDisplayForRect (getScreenBounds()) : displays.getPrimaryDisplay();
    if (d != nullptr)
    {
        const float room = (float) d->userArea.getHeight() - 70.0f;   // barre de titre de la fenêtre du plugin
        if (room > 200.0f) k = juce::jmin (k, room / (float) content.heightNow());
    }
    return juce::jmax (0.5f, k);
}

void CompEditor::resized()
{
    content.setBounds (0, 0, EditorContent::W, content.heightNow());
}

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
    // la fenêtre se redimensionne au coin ou par l'hôte, proportions gardées
    setResizable (true, true);
    applyScale (proc.uiScale);
}

CompEditor::~CompEditor()
{
    proc.apvts.removeParameterListener (spec (pModel).id, this);
}

void CompEditor::applyScale (float s)
{
    proc.uiScale = juce::jlimit (0.5f, 2.0f, s);
    const float k = effectiveScale();
    const int h = content.heightNow();
    applying = true;
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio ((double) EditorContent::W / (double) h);
        c->setSizeLimits (juce::roundToInt (EditorContent::W * 0.5f), juce::roundToInt ((float) h * 0.5f),
                          EditorContent::W * 2, h * 2);
    }
    content.setTransform (juce::AffineTransform::scale (k));
    setSize (juce::roundToInt (EditorContent::W * k), juce::roundToInt ((float) h * k));
    applying = false;
}

// l'échelle choisie, réduite si la fenêtre dépasserait la hauteur de l'écran (façades hautes).
// Le calcul se fait à l'écran réel : l'hôte peut agrandir la fenêtre (mise à l'échelle Windows, Cubase),
// ce que mesure le rapport entre la taille à l'écran et la taille propre de l'éditeur.
float CompEditor::effectiveScale() const
{
    float k = proc.uiScale;
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const bool shown = isShowing() && getHeight() > 0;
    const auto* d = shown ? displays.getDisplayForRect (getScreenBounds()) : displays.getPrimaryDisplay();
    if (d != nullptr)
    {
        const float host = shown ? juce::jmax (0.5f, (float) getScreenBounds().getHeight() / (float) getHeight()) : 1.0f;
        const float room = (float) d->userArea.getHeight() - 110.0f;   // barres de titre de l'hôte et de la fenêtre
        if (room > 200.0f) k = juce::jmin (k, room / ((float) content.heightNow() * host));
    }
    return juce::jmax (0.4f, k);
}

void CompEditor::moved()
{
    // passage sur un autre écran : on recalcule
    if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        if (d->userArea.getY() != lastDisplayTop) { lastDisplayTop = d->userArea.getY(); triggerAsyncUpdate(); }
}

void CompEditor::resized()
{
    if (! applying && getWidth() > 0)
    {
        // redimensionnée au coin ou par l'hôte : l'échelle suit la largeur
        const float k = (float) getWidth() / (float) EditorContent::W;
        proc.uiScale = juce::jlimit (0.5f, 2.0f, k);
        content.setTransform (juce::AffineTransform::scale (k));
    }
    content.setBounds (0, 0, EditorContent::W, content.heightNow());
}

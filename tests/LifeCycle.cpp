// Cycle de vie complet, comme un hôte : ouverture de la fenêtre, clics, audio, fermeture, destruction.
// Chaque étape s'exécute sur la boucle de messages (minuteur), pour laisser passer repaints et messages async.
#include "../Source/PluginEditor.h"
#include <cstdio>

struct Driver : juce::Timer
{
    std::vector<std::function<void()>> steps;
    size_t next = 0;
    void timerCallback() override
    {
        if (next < steps.size()) { steps[next++](); return; }
        stopTimer();
        std::printf ("Cycle de vie OK\n");
        juce::MessageManager::getInstance()->stopDispatchLoop();
    }
};

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<CompProcessor> p;
    std::unique_ptr<juce::AudioProcessorEditor> ed;
    juce::AudioBuffer<float> buf (4, 512);
    juce::MidiBuffer midi;
    Driver d;
    auto& S = d.steps;
    auto audio = [&] { for (int i = 0; i < 10; ++i) { for (int c = 0; c < 2; ++c) for (int s = 0; s < 512; ++s) buf.setSample (c, s, 0.5f * std::sin (s * 0.05f)); p->processBlock (buf, midi); } };
    auto panel = [&]() -> SimpleView& { return static_cast<EditorContent*> (ed->getChildComponent (0))->getPanel(); };

    for (int round = 0; round < 2; ++round)
    {
        S.push_back ([&] {
            p.reset (static_cast<CompProcessor*> (createPluginFilter()));
            p->setPlayConfigDetails (2, 2, 48000.0, 512);
            p->prepareToPlay (48000.0, 512);
            audio();
        });
        for (int open = 0; open < 2; ++open)
        {
            S.push_back ([&] {
                ed.reset (p->createEditor());
                ed->addToDesktop (juce::ComponentPeer::windowHasTitleBar);
                ed->setVisible (true);
            });
            for (int y = 0; y < SimpleView::logicalHeight; y += 6)
                S.push_back ([&, y] {
                    auto& v = panel();
                    for (int x = 0; x < v.getWidth(); x += 20)
                    {
                        juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), { (float) x, (float) y }, {}, 1.0f, 0, 0, 0, 0,
                                            &v, &v, juce::Time::getCurrentTime(), { (float) x, (float) y }, juce::Time::getCurrentTime(), 1, false);
                        v.mouseMove (e);
                        v.mouseDown (e);
                    }
                    audio();
                });
            S.push_back ([&] { panel().settleMeters(); });
            S.push_back ([&] {
                p->editorBeingDeleted (ed.get());
                ed->removeFromDesktop();
                ed.reset();
            });
            S.push_back ([&] { audio(); });
        }
        S.push_back ([&] {
            juce::MemoryBlock mb;
            p->getStateInformation (mb);
            p->setStateInformation (mb.getData(), (int) mb.getSize());
            p->releaseResources();
            p.reset();
        });
    }
    d.startTimer (5);
    juce::MessageManager::getInstance()->runDispatchLoop();
    return 0;
}

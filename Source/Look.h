// Chènevières Comp — polices, couleurs et images communes
#pragma once
#include <JuceHeader.h>
#include "BinaryData.h"

namespace look
{
inline const juce::Colour gold { 0xffe8a33a };
inline const juce::Colour goldDim { 0xffc8892f };
inline const juce::Colour text { 0xfff5ecde };
inline const juce::Colour textDim { 0xffaaa092 };
inline const juce::Colour label { 0xff968c80 };
inline const juce::Colour boxFill { 0xff161412 };
inline const juce::Colour boxLine { 0xff4e463c };

// Polices et images partagées. Elles sont libérées à l'arrêt de JUCE (DeletedAtShutdown),
// quand l'hôte détruit la dernière instance du plugin, et non au déchargement de la DLL :
// sous Windows, libérer une police DirectWrite ou une image Direct2D à ce moment-là fait planter l'hôte.
struct Resources : private juce::DeletedAtShutdown
{
    Resources();
    ~Resources() override;
    juce::Typeface::Ptr t500, t600, t700, interM, interSb;
    std::map<juce::String, juce::Image> images;
    JUCE_DECLARE_SINGLETON_SINGLETHREADED_MINIMAL_INLINE (Resources)
};

inline juce::Typeface::Ptr typeface (int weight)
{
    auto* r = Resources::getInstance();
    return weight >= 700 ? r->t700 : weight >= 600 ? r->t600 : r->t500;
}

inline juce::Font inter (float height, bool semibold = false)
{
    auto* r = Resources::getInstance();
    return juce::Font (juce::FontOptions (semibold ? r->interSb : r->interM).withHeight (height));
}

inline juce::Font font (float height, int weight = 700)
{
    return juce::Font (juce::FontOptions (typeface (weight)).withHeight (height));
}

// Image intégrée par son nom de fichier (ex. "a2500_panel.jpg"), gardée en cache
inline juce::Image image (const juce::String& fileName)
{
    auto& cache = Resources::getInstance()->images;
    auto it = cache.find (fileName);
    if (it != cache.end()) return it->second;
    int size = 0;
    const auto resName = fileName.removeCharacters ("-").replaceCharacter ('.', '_');
    juce::Image img;
    if (const char* data = BinaryData::getNamedResource (resName.toRawUTF8(), size))
        img = juce::ImageCache::getFromMemory (data, size);
    cache[fileName] = img;
    return img;
}
} // namespace look

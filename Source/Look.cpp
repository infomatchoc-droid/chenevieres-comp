#include "Look.h"

namespace look
{
Resources::Resources()
{
    t500 = juce::Typeface::createSystemTypefaceFor (BinaryData::RobotoCondensed500_ttf, BinaryData::RobotoCondensed500_ttfSize);
    t600 = juce::Typeface::createSystemTypefaceFor (BinaryData::RobotoCondensed600_ttf, BinaryData::RobotoCondensed600_ttfSize);
    t700 = juce::Typeface::createSystemTypefaceFor (BinaryData::RobotoCondensed700_ttf, BinaryData::RobotoCondensed700_ttfSize);
    interM = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf, BinaryData::InterMedium_otfSize);
    interSb = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_otf, BinaryData::InterSemiBold_otfSize);
}

Resources::~Resources()
{
    clearSingletonInstance();
}
} // namespace look

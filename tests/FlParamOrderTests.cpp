#include "../fl/FlParamOrder.h"
#include "PluginProcessor.h"
#include <catch2/catch_test_macros.hpp>

using namespace afax;

TEST_CASE ("The frozen FL parameter list covers every parameter", "[fl]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor processor;

    juce::StringArray listed;
    for (const auto* id : flParamIds)
        listed.add (id);

    juce::String missing;
    for (auto* p : processor.getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p); withId != nullptr && ! listed.contains (withId->paramID))
            missing << "\"" << withId->paramID << "\",\n";
    INFO ("Add these lines at the END of fl/FlParamIds.inc:\n" << missing);
    CHECK (missing.isEmpty());

    // A removed or duplicated ID would shift every later parameter in saved FL projects.
    const auto order = flParameterOrder (processor);
    REQUIRE (order.size() == std::size (flParamIds));
    for (size_t i = 0; i < order.size(); ++i)
        CHECK (dynamic_cast<juce::AudioProcessorParameterWithID*> (order[i])->paramID == flParamIds[i]);
}

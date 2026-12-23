// Prints every parameter and factory preset of ÄfÄX as JSON, read from the real processor.
// tools/manual/build_manual.py turns it into the manual and the Preset Reference.
#include "PluginProcessor.h"
#include "Presets.h"
#include "StackPresets.h"
#include "effects/EffectRegistry.h"
#include "../fl/FlParamOrder.h"
#include <iostream>
using namespace afax;
static juce::String js(const juce::String& s){ return juce::JSON::toString(juce::var(s)); }
int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor proc;
    auto& st = proc.getState();
    std::cout << "{\"params\":[";
    bool first = true;
    for (auto* p : proc.getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p);
        if (!rp) continue;
        auto r = rp->getNormalisableRange();
        juce::String choices;
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(p)) choices = c->choices.joinIntoString("|");
        if (!first) std::cout << ",\n"; first = false;
        std::cout << "{\"id\":" << js(rp->paramID) << ",\"name\":" << js(rp->getName(200))
                  << ",\"min\":" << r.start << ",\"max\":" << r.end
                  << ",\"def\":" << rp->convertFrom0to1(rp->getDefaultValue())
                  << ",\"defText\":" << js(rp->getText(rp->getDefaultValue(), 100))
                  << ",\"minText\":" << js(rp->getText(0.0f, 100)) << ",\"maxText\":" << js(rp->getText(1.0f, 100))
                  << ",\"choices\":" << js(choices) << "}";
    }
    std::cout << "],\n\"ui\":[";
    first = true;
    for (int i = 0; i < numEffects; ++i)
    {
        auto& e = proc.getEffectHost().get(i);
        for (auto& s : e.getUiParams())
        {
            if (!first) std::cout << ",\n"; first = false;
            std::cout << "{\"id\":" << js(s.id) << ",\"label\":" << js(s.label) << ",\"simple\":" << (s.simple?"true":"false") << ",\"group\":" << js(s.group) << ",\"help\":" << js(s.help) << "}";
        }
    }
    std::cout << "],\n\"targets\":["; // what each value of motion_target moves
    first = true;
    for (const auto* id : flParamIds)
    {
        std::cout << (first ? "" : ",") << js (id);
        first = false;
    }
    std::cout << "],\n\"stacks\":[";
    first = true;
    for (auto& stack : getStackPresets())
    {
        std::cout << (first ? "" : ",\n") << "{\"name\":" << js (juce::String::fromUTF8 (stack.name)) << ",\"steps\":[";
        first = false;
        bool f2 = true;
        for (auto& step : stack.steps)
        {
            auto key = getEffectInfo (step.effect).key;
            std::cout << (f2 ? "" : ",") << "[\"" << std::string (key) << "\"," << js (juce::String::fromUTF8 (step.preset)) << "]";
            f2 = false;
        }
        std::cout << "]}";
    }
    std::cout << "],\n\"presets\":[";
    first = true;
    for (auto& fp : getFactoryPresets())
    {
        if (!first) std::cout << ",\n"; first = false;
        auto key = getEffectInfo(fp.effect).key;
        std::cout << "{\"fx\":\"" << std::string(key) << "\",\"name\":" << js(juce::String::fromUTF8(fp.name)) << ",\"v\":[";
        bool f2 = true;
        for (auto& [k, v] : fp.values) { if(!f2) std::cout << ","; f2=false; std::cout << "[\"" << k << "\"," << v << "]"; }
        std::cout << "]}";
    }
    std::cout << "]}\n";
    return 0;
}

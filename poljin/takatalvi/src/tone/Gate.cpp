// Copied from github.com/derpmunster/takatalvi, core/src/tone/Gate.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "StringGate.h"
#include <tkt/Models.h>

namespace tkt {
using namespace tone;

namespace {

class Gate final : public Processor
{
public:
    void prepare (double sampleRate, int) override
    {
        ear_.prepare (sampleRate);
        ear_.setThreshold (threshold_);
        ear_.setRelease (release_);
    }
    void reset() noexcept override { ear_.reset(); }
    /** The gain itself always slides, so a turned knob needs no smoothing of its own. */
    void setParam (int index, float normalised) noexcept override
    {
        if (index == 0 && readParam (normalised, threshold_)) ear_.setThreshold (threshold_);
        if (index == 1 && readParam (normalised, release_)) ear_.setRelease (release_);
    }
    void process (float* l, float* r, int n, const Context& context) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            const double g = ear_ (context.clean[i]);
            l[i] = static_cast<float> (tame (l[i]) * g);
            r[i] = static_cast<float> (tame (r[i]) * g);
        }
    }
    int latencySamples() const noexcept override { return 0; }

private:
    StringGate ear_;
    double threshold_ = 0.5, release_ = 0.5;
};

} // namespace

std::unique_ptr<Processor> makeGate() { return std::make_unique<Gate>(); }

} // namespace tkt

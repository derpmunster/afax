#include "Unique.h"

namespace poljin {

namespace {
struct Nothing final : tkt::Processor
{
    void prepare (double, int) override {}
    void reset() noexcept override {}
    void setParam (int, float) noexcept override {}
    void process (float*, float*, int, const tkt::Context&) noexcept override {}
    int latencySamples() const noexcept override { return 0; }
    bool copyStateFrom (const Processor&) noexcept override { return true; }
};
} // namespace

std::unique_ptr<tkt::Processor> makeNothing() { return std::make_unique<Nothing>(); }

} // namespace poljin

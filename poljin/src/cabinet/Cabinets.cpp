#include "Cabinets.h"
#include "MicCabinet.h"

namespace poljin {

const std::array<CabinetInfo, kNumCabinets>& cabinetTable() noexcept
{
    static constexpr std::array<CabinetInfo, kNumCabinets> table { {
        { "1x12 open", false }, { "2x12 open", true }, { "2x12 closed", false }, { "4x12 vintage", true },
        { "4x12 modern", true }, { "4x10 open", false }, { "8x10 bass", false }, { "Small practice box", true }, { "Own cabinet", true },
    } };
    return table;
}

const std::array<std::string_view, kNumMics>& micNames() noexcept
{
    static constexpr std::array<std::string_view, kNumMics> names { "Dynamic", "Ribbon", "Condenser" };
    return names;
}

namespace {

/** One of Takatalvi's three, with one microphone. The microphone's kind and the second one do nothing in it yet. */
class FromTakatalvi final : public tkt::Processor
{
public:
    explicit FromTakatalvi (int model) : cabinet_ (tkt::makeGuitarCabinet()), model_ (model) {}

    void prepare (double rate, int maxBlock) override
    {
        cabinet_->prepare (rate, maxBlock);
        cabinet_->setParam (2, static_cast<float> (model_) / 2.0f);
    }
    void reset() noexcept override { cabinet_->reset(); }
    void setParam (int index, float v) noexcept override
    {
        if (index == CabPosition) cabinet_->setParam (0, v);
        if (index == CabDistance) cabinet_->setParam (1, v);
    }
    void process (float* l, float* r, int n, const tkt::Context& c) noexcept override { cabinet_->process (l, r, n, c); }
    int latencySamples() const noexcept override { return cabinet_->latencySamples(); }
    void hurry (bool on) noexcept override { cabinet_->hurry (on); }

private:
    std::unique_ptr<tkt::Processor> cabinet_;
    const int model_;
};

} // namespace

std::unique_ptr<tkt::Processor> makeCabinet (CabinetKind k)
{
    if (const auto* model = cab::cabinetModel (k)) return cab::makeMicCabinet (*model);
    switch (k)
    {
        case CabinetKind::OneOpen:
        case CabinetKind::FourTensOpen: return std::make_unique<FromTakatalvi> (1);
        case CabinetKind::SmallBox:     return std::make_unique<FromTakatalvi> (2);
        default:                        return std::make_unique<FromTakatalvi> (0);
    }
}

std::unique_ptr<tkt::Processor> makeOwnCabinet (const tkt::Impulse& i) { return tkt::makeImpulseCabinet (i); }

} // namespace poljin

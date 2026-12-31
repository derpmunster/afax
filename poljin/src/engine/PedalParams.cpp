#include "PedalParams.h"

namespace poljin {

const std::vector<PedalParam>& pedalParams()
{
    static const auto all = []
    {
        std::vector<PedalParam> out;
        for (int copy = 1; copy <= kPedalCopies; ++copy)
            for (const auto& info : pedalTable())
            {
                const auto id = "ped_" + std::string (info.id) + "_" + std::to_string (copy) + "_";
                const auto name = std::string (info.name) + (copy == 1 ? " " : " " + std::to_string (copy) + " ");
                const PedalId pedal { info.type, copy };
                out.push_back ({ pedal, PedalParam::Kind::On, -1, id + "on", name + "On", 1.0f });
                for (int k = 0; k < info.numKnobs; ++k)
                {
                    const auto& knob = info.knobs[static_cast<std::size_t> (k)];
                    out.push_back ({ pedal, PedalParam::Kind::Knob, k, id + std::string (knob.id), name + std::string (knob.name), knob.def });
                }
                for (int m = 0; m < info.numMenus; ++m)
                {
                    const auto& menu = info.menus[static_cast<std::size_t> (m)];
                    out.push_back ({ pedal, PedalParam::Kind::Menu, menuIndex (m), id + std::string (menu.id), name + std::string (menu.name), 0.0f });
                }
            }
        return out;
    }();
    return all;
}

int findPedalParam (std::string_view id)
{
    const auto& all = pedalParams();
    for (std::size_t i = 0; i < all.size(); ++i)
        if (all[i].id == id) return static_cast<int> (i);
    return -1;
}

} // namespace poljin

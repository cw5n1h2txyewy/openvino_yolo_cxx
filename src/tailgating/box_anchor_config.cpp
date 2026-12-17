#include "tailgating/box_anchor_config.hpp"

#include <array>
#include <stdexcept>
#include <string>
#include <utility>

namespace tailgating
{
    detect_utils::BoxAnchor read_box_anchor(const nlohmann::json &config)
    {
        const auto anchor = config.find("anchor");
        if (anchor == config.end())
        {
            return {};
        }

        if (anchor->is_string())
        {
            using detect_utils::FilterLocation;
            constexpr std::array presets{
                std::pair{"center", FilterLocation::Center},
                std::pair{"left_center", FilterLocation::LeftCenter},
                std::pair{"right_center", FilterLocation::RightCenter},
                std::pair{"top_center", FilterLocation::TopCenter},
                std::pair{"bottom_center", FilterLocation::BottomCenter},
                std::pair{"top_left", FilterLocation::LeftTop},
                std::pair{"top_right", FilterLocation::RightTop},
                std::pair{"bottom_left", FilterLocation::LeftBottom},
                std::pair{"bottom_right", FilterLocation::RightBottom}};
            const auto &name = anchor->get_ref<const std::string &>();
            for (const auto &[preset, location] : presets)
            {
                if (name == preset)
                {
                    return detect_utils::anchor_for_location(location);
                }
            }
            throw std::invalid_argument("anchor has an unknown preset: " + name);
        }

        if (!anchor->is_array() || anchor->size() != 2 ||
            !anchor->at(0).is_number() || !anchor->at(1).is_number())
        {
            throw std::invalid_argument("anchor must be a preset name or [alpha, beta]");
        }
        const detect_utils::BoxAnchor result{anchor->at(0).get<double>(), anchor->at(1).get<double>()};
        if (!result.valid())
        {
            throw std::invalid_argument("anchor coordinates must be in [0, 1]");
        }
        return result;
    }
}

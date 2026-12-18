#pragma once

#include <map>
#include <string>
#include <variant>
#include "tailgating/passage_timing.hpp"
#include "tailgating/roi_occupancy.hpp"

namespace tailgating
{
    /// 已启用区域的标识到所选尾随方法配置的映射，每个区域只启用一种方法。
    using RegionConfigs = std::map<std::string, std::variant<RoiOccupancyConfig, PassageTimingConfig>>;
}

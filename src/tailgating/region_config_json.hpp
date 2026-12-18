#pragma once

#include <nlohmann/json.hpp>
#include "tailgating/region_config.hpp"

namespace tailgating
{
    /**
     * @brief 读取并校验启用的安检区域，兼容原来的单区域配置。
     * @param[in] config 模型配置中的 tailgating 对象。
     * @return 按区域标识排列的启用配置。enabled 缺省时为 true，旧配置使用 default 作为区域标识。
     * @throws std::invalid_argument 区域或方法配置无效时，异常包含对应区域路径。
     */
    RegionConfigs read_region_configs(const nlohmann::json &config);
}

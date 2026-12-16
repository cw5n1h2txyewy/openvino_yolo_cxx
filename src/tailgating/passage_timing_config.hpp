#pragma once

#include <nlohmann/json.hpp>
#include "tailgating/passage_timing.hpp"

namespace tailgating
{
    /**
     * @brief 读取并校验 passage_timing 方法的 JSON 参数。
     * @param[in] config 模型配置中的 tailgating.passage_timing 对象。
     * @return 单通道的时间差规则和几何配置。
     * @throws std::invalid_argument 字段值不合法或启用规则缺少参考线时。
     */
    PassageTimingConfig read_passage_timing_config(const nlohmann::json &config);
}

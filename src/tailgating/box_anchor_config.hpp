#pragma once

#include <nlohmann/json.hpp>
#include "utils/box_anchor.hpp"

namespace tailgating
{
    /**
     * @brief 读取尾随方法可选的框内定位点。
     * @param[in] config 所选尾随方法的配置对象。
     * @return 预设名称或自定义坐标对应的定位点。省略字段时返回中心。
     * @throws std::invalid_argument 预设未知或坐标格式、范围无效。
     */
    detect_utils::BoxAnchor read_box_anchor(const nlohmann::json &config);
}

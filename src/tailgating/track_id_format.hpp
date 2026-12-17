#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace tailgating
{
    /**
     * @brief 格式化标签和日志共用的 Track ID 列表。
     * @param[in] ids 已按显示顺序排列的 Track ID。
     * @return 以逗号和空格分隔的 ID 文本，列表为空时返回空字符串。
     */
    inline std::string format_track_ids(const std::vector<std::uint64_t> &ids)
    {
        std::string text;
        for (const auto id : ids)
        {
            if (!text.empty())
            {
                text += ", ";
            }
            text += std::to_string(id);
        }
        return text;
    }
}

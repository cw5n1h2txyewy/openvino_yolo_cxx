#pragma once

#include <opencv2/core.hpp>

namespace Global
{
    struct YoloDetectBox;
}

namespace detect_utils
{
    /// 检测框的九个预设定位点。
    enum class FilterLocation : int
    {
        Center,
        LeftCenter,
        RightCenter,
        TopCenter,
        BottomCenter,
        LeftTop,
        RightTop,
        LeftBottom,
        RightBottom
    };

    /// 检测框内的相对坐标。左上角为 [0, 0]，右下角为 [1, 1]。
    struct BoxAnchor
    {
        double alpha = 0.5; ///< 从框左边起算的宽度比例。
        double beta = 0.5;  ///< 从框顶部起算的高度比例。

        /// 两个分量均为 [0, 1] 内的数值时返回 true。
        constexpr bool valid() const
        {
            return this->alpha >= 0.0 && this->alpha <= 1.0 && this->beta >= 0.0 && this->beta <= 1.0;
        }
    };

    /**
     * @brief 将预设位置转换为检测框内的相对坐标。
     * @param[in] location 检测框上的预设位置。
     * @return 该预设对应的框内定位点。
     */
    BoxAnchor anchor_for_location(FilterLocation location);

    /**
     * @brief 将框内定位点换算成原图像素坐标。
     * @param[in] box 以原图像素坐标表示的检测框。
     * @param[in] anchor 检测框内部的相对坐标。
     * @return 保留小数的原图像素坐标。
     * @throws std::invalid_argument 定位点分量超出 [0, 1]。
     */
    cv::Point2d box_anchor_point(const Global::YoloDetectBox &box, BoxAnchor anchor);
}

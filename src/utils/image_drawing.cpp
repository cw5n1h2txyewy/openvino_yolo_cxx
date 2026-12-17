#include "utils/image_drawing.hpp"

#include <algorithm>
#include <opencv2/imgproc.hpp>

namespace detect_utils
{
    namespace
    {
        constexpr int label_font = cv::FONT_HERSHEY_SIMPLEX;

        /**
         * @brief 在已确定的位置先绘制描边，再覆盖彩色文字。
         * @param[in,out] image 待绘制的图像。
         * @param[in] label 标签文字。
         * @param[in] origin 标签基线起点，使用图像像素坐标。
         * @param[in] color 文字颜色。
         * @param[in] scale 字号倍率。
         * @param[in] thickness 彩色文字的像素粗细。
         * @param[in] outline_thickness 黑色描边的像素粗细。
         */
        void draw_outlined_text(cv::Mat &image, const std::string &label, cv::Point origin,
                                const cv::Scalar &color, double scale, int thickness, int outline_thickness)
        {
            cv::putText(image, label, origin, label_font, scale, cv::Scalar(0, 0, 0), outline_thickness, cv::LINE_AA);
            cv::putText(image, label, origin, label_font, scale, color, thickness, cv::LINE_AA);
        }
    }

    void draw_geometry_label(cv::Mat &image, const std::string &label, cv::Point anchor,
                             const cv::Scalar &color, double font_scale, int outline_thickness)
    {
        if (image.empty() || label.empty())
        {
            return;
        }
        constexpr int padding = 4;
        constexpr int thickness = 1;
        int baseline = 0;
        const auto size = cv::getTextSize(label, label_font, font_scale, thickness, &baseline);
        const int minimum_y = size.height + padding;
        const cv::Point origin{
            std::clamp(anchor.x, padding, std::max(padding, image.cols - size.width - padding)),
            std::clamp(anchor.y, minimum_y, std::max(minimum_y, image.rows - baseline - padding))};
        draw_outlined_text(image, label, origin, color, font_scale, thickness, outline_thickness);
    }

    void draw_top_right_label(cv::Mat &image, const std::string &label, const cv::Scalar &color,
                              int vertical_offset, double font_scale, int outline_thickness)
    {
        if (image.empty() || label.empty())
        {
            return;
        }
        constexpr int padding = 10;
        constexpr int thickness = 2;
        // 缩小字号后重新测量，右侧边距以最终文字宽度为准。
        const int width = cv::getTextSize(label, label_font, font_scale, thickness, nullptr).width;
        const double available_width = std::max(1, image.cols - 2 * padding);
        const double scale = font_scale * std::min(1.0, available_width / width);
        const auto size = cv::getTextSize(label, label_font, scale, thickness, nullptr);
        const cv::Point origin(std::max(0, image.cols - padding - size.width),
                               vertical_offset + size.height + padding);
        draw_outlined_text(image, label, origin, color, scale, thickness, outline_thickness);
    }
}

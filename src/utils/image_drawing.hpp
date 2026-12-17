#pragma once

#include <string>
#include <opencv2/core.hpp>

namespace detect_utils
{
    /**
     * @brief 在几何图形旁绘制带黑色描边的标签，将文字起点限制在画面边距内。
     * @param[in,out] image 待绘制的图像。
     * @param[in] label 标签文字。
     * @param[in] anchor 标签基线的首选起点，使用图像像素坐标。
     * @param[in] color 文字颜色。
     * @param[in] font_scale 字号倍率。
     * @param[in] thickness 彩色文字的像素粗细，默认 1。
     * @param[in] outline_thickness 黑色描边的像素粗细，默认 4。
     */
    void draw_geometry_label(cv::Mat &image, const std::string &label, cv::Point anchor,
                             const cv::Scalar &color, double font_scale, int thickness = 1, int outline_thickness = 4);

    /**
     * @brief 在图像右上角绘制带描边的标签，文字过宽时缩小字号。
     * @param[in,out] image 待绘制的图像。
     * @param[in] label 标签文字。
     * @param[in] color 文字颜色。
     * @param[in] vertical_offset 相对于默认顶部位置的像素偏移，用于为多行标签排布。
     * @param[in] font_scale 文字缩放前的字号倍率。
     * @param[in] thickness 彩色文字的像素粗细，默认 2。
     * @param[in] outline_thickness 黑色描边的像素粗细，默认 4。
     */
    void draw_top_right_label(cv::Mat &image, const std::string &label, const cv::Scalar &color,
                              int vertical_offset, double font_scale, int thickness = 2, int outline_thickness = 4);
}

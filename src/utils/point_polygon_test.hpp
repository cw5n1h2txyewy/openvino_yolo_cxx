#ifndef POINT_POLYGON_TEST_HPP
#define POINT_POLYGON_TEST_HPP
#pragma once

#include <iostream>
#include <vector>
#include <string>
#include <opencv2/opencv.hpp>
#include "../global_vars.hpp"
#include "box_anchor.hpp"

namespace detect_utils
{
    /**
     * @brief box 多边形测试
     * @param box YOLO 检测框
     * @param polygon 顶点集合
     * @param filter_location 筛选位置
     * @param measureDist 是否返回距离
     * @return 不测距时返回拓扑位置（外部为 -1、边界为 0、内部为 1），测距时返回有符号像素距离。
     */
    double box_polygon_test(
        const Global::YoloDetectBox &box,
        const std::vector<cv::Point> &polygon,
        const FilterLocation filter_location = FilterLocation::Center,
        bool measureDist = false);

    /**
     * @brief 判断检测框的自定义定位点与多边形的位置关系。
     * @param[in] box 以原图像素坐标表示的检测框。
     * @param[in] polygon 以原图像素坐标表示的多边形顶点。
     * @param[in] anchor 检测框内的相对坐标，分量在 [0, 1] 内。
     * @param[in] measureDist 是否计算到最近边界的有符号像素距离。
     * @return 外部为负、边界为零、内部为正。测距关闭时为 -1、0 或 1。
     */
    double box_polygon_test(
        const Global::YoloDetectBox &box,
        const std::vector<cv::Point> &polygon,
        BoxAnchor anchor,
        bool measureDist = false);

    /**
     * @brief 计算两个区域的 IOU
     * @param polygon1 第一个区域
     * @param polygon2 第二个区域
     * @param use_ioa 是否使用 IOA (bool，默认为 false)，IOA 指的是交的面积占 polygon2 的面积
     * @return IOU 或 IOA 值
     */
    double calc_polygons_iou(
        const std::vector<cv::Point> &polygon1,
        const std::vector<cv::Point> &polygon2,
        const bool use_ioa = false);

    /**
     * @brief 在多边形区域内过滤 YOLO 检测框
     * @param boxes YOLO 检测框的集合 (std::vector<Global::YoloDetectBox>)
     * @param polygon 表示多边形顶点的集合 (std::vector<cv::Point>)
     * @param inside 是否只保留多边形内部的检测框 (bool，默认为 true)
     * @param filter_location 筛选位置 (FilterLocation，默认为 FilterLocation::Center)
     * @return 在多边形内的检测框 index 集合 (std::vector<int>)
     */
    std::vector<int> filter_box_ids_by_polygon(
        const std::vector<Global::YoloDetectBox> &boxes,
        const std::vector<cv::Point> &polygon,
        const bool inside = true,
        const FilterLocation filter_location = FilterLocation::Center);

    /**
     * @brief 在多边形区域内过滤 YOLO 检测框
     * @param boxes YOLO 检测框的集合 (std::vector<Global::YoloDetectBox>)
     * @param polygon 表示多边形顶点的集合 (std::vector<cv::Point>)
     * @param inside 是否只保留多边形内部的检测框 (bool，默认为 true)
     * @param filter_location 筛选位置 (FilterLocation，默认为 FilterLocation::Center)
     * @return 在多边形内的检测框集合 (std::vector<Global::YoloDetectBox>)
     */
    std::vector<Global::YoloDetectBox> filter_boxes_by_polygon(
        const std::vector<Global::YoloDetectBox> &boxes,
        const std::vector<cv::Point> &polygon,
        const bool inside = true,
        const FilterLocation filter_location = FilterLocation::Center);

    /**
     * @brief 在图像上绘制封闭的多边形线条
     * @param image 要在其上绘制的图像 (cv::Mat)
     * @param polygon_points 多边形的顶点集合 (std::vector<cv::Point>)
     * @param color 线条颜色 (cv::Scalar，例如 cv::Scalar(0, 255, 0) 为绿色)
     * @param thickness 线条粗细 (int，默认为 2)
     */
    void draw_closed_polygon(
        cv::Mat &image,
        const std::vector<cv::Point> &polygon_points,
        const cv::Scalar &color = {0, 255, 255},
        const int thickness = 2);

    void test_filter_boxes_by_polygon(bool show_windows = true);

    void test_calc_polygons_iou(bool show_windows = true);
}

#endif // POINT_POLYGON_TEST_HPP

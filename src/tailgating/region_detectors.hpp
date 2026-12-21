#pragma once

#include "tailgating/region_config.hpp"

namespace tailgating
{
    /// 一帧的检测结果，使用配置中的区域标识索引。
    using RegionResults = std::map<std::string, std::variant<OccupancyResult, PassageTimingResult>>;

    /// 为一个输入流分别维护各安检区域的检测状态。
    class RegionDetectors
    {
    public:
        /**
         * @brief 为配置中的每个区域创建一个检测器。
         * @param[in] configs 已校验的区域配置。
         * @param[in,out] log 可选告警日志，提供时须覆盖本实例的生命周期。
         */
        explicit RegionDetectors(
            const RegionConfigs &configs,
            std::ostream *const log = nullptr);

        /// 返回当前启用的方法对应的输出文件后缀。
        std::string_view output_suffix() const;

        /**
         * @brief 使用原始检测框计算各区域的人数。
         * @param[in] image_size 原图尺寸。
         * @param[in] boxes 当前帧的检测框。
         * @param[in] frame_number 普通视频的帧号，从 1 开始。静态图像使用默认值 0。
         * @return 当前帧各人数检测区域的结果。
         */
        RegionResults detect(
            const cv::Size image_size,
            const std::vector<Global::YoloDetectBox> &boxes,
            const int frame_number = 0);

        /**
         * @brief 将已确认的跟踪框交给各区域检测器，并更新各自的告警状态。
         * @param[in] image_size 原图尺寸。
         * @param[in] track_boxes 当前帧的已确认跟踪框。
         * @param[in] frame_number 输入帧号，从 1 开始。
         * @param[in] timestamp_seconds 取帧时的单调时间戳，单位为秒，须严格递增。
         * @return 各区域的人数检测结果或包含人数、新候选及持续告警状态的通行时间差结果。
         */
        RegionResults detect_tracked_frame(
            const cv::Size image_size,
            const std::vector<Global::YoloDetectBox> &track_boxes,
            const int frame_number,
            const double timestamp_seconds);

        /**
         * @brief 按区域绘制几何轮廓和本帧结果。
         * @param[in,out] frame 待绘制图像。
         * @param[in] results 本实例为该帧返回的区域结果。
         * @param[in] label_y 右上角首个区域标签距顶部的像素偏移，默认为 0。
         */
        void draw(
            cv::Mat &frame,
            const RegionResults &results,
            int label_y = 0) const;

    private:
        std::map<std::string, std::variant<RoiOccupancy, PassageTiming>> detectors_;
    };
}

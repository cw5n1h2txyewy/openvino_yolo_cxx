#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>
#include <opencv2/core.hpp>
#include "utils/box_anchor.hpp"

namespace Global
{
    struct YoloDetectBox;
}

namespace tailgating
{
    /// 区域人数检测的通道配置。
    struct RoiOccupancyConfig
    {
        std::vector<cv::Point2f> roi; ///< 沿边界排列的归一化原图坐标。
        detect_utils::BoxAnchor anchor; ///< 人体框内的计数定位点。
    };

    /**
     * @brief 单帧的通道占用结果。
     * @details 普通检测按人体框计数，跟踪模式按不同的人员 Track ID 计数。
     */
    struct OccupancyResult
    {
        std::size_t people_count = 0;         ///< 当前帧通道内的人数。
        std::vector<std::uint64_t> track_ids; ///< 通道内有效的 Track ID，升序且无重复。普通检测时为空。

        /// 创建人数为零且无新告警的结果。
        OccupancyResult() = default;

        /**
         * @brief 按给定人数、轨迹 ID 和新告警标志构造检测结果。
         * @param[in] people_count 当前帧通道内的人数。
         * @param[in] track_ids 已排序且去重的通道内 Track ID。
         * @param[in] new_alarm 本次检测是否产生新的告警事件。
         */
        OccupancyResult(
            const std::size_t people_count,
            std::vector<std::uint64_t> track_ids = {},
            const bool new_alarm = false);

        /**
         * @brief 根据当前帧人数判断告警状态。
         * @retval true 通道内有两人或以上。
         * @retval false 通道内少于两人。
         * @note 即使同一组 Track ID 已经记录过告警，当前帧仍按实际人数判断。上报新告警应使用 is_new_alarm()。
         */
        bool is_alarm_active() const;

        /**
         * @brief 查询本次检测是否产生新的告警事件。
         * @retval true 本次检测产生新告警，可对外上报。
         * @retval false 本次检测未产生新告警。
         */
        bool is_new_alarm() const;

    private:
        friend class RoiOccupancy;
        bool new_alarm_ = false; ///< 由检测器根据告警去重状态设置。
    };

    /**
     * @brief 统计单个通道内的人数，按需绘制结果和记录告警。
     * @details 人体框的定位点落在通道多边形内或边界上时计入人数。每个输入的每个区域使用一个实例，
     *          视频帧按播放顺序传入，以维护告警状态和已经记录的 Track ID 组合。
     */
    class RoiOccupancy
    {
    public:
        static constexpr std::string_view method_name = "roi_occupancy"; ///< JSON 配置中的方法名。
        using Result = OccupancyResult; ///< 当前帧的检测结果类型。

        /**
         * @brief 根据通道配置创建区域人数检测器。
         * @param[in] config 已校验的区域与定位点配置。
         * @param[in,out] log 可选日志流，其生命周期须覆盖本实例。
         * @param[in] region_id 日志和画面中的区域标识，可留空。
         */
        explicit RoiOccupancy(
            RoiOccupancyConfig config,
            std::ostream *const log,
            const std::string_view region_id);

        /**
         * @brief 创建区域人数检测器并保存通道区域。
         * @param[in] normalized_roi 已校验的多边形顶点，沿边界顺序排列。坐标相对于原图左上角
         *                            归一化到 [0, 1]。空列表表示禁用。
         * @param[in,out] log 可选日志流，默认值 `nullptr` 表示只返回检测结果。
         *                    提供日志流时，其生命周期须覆盖本实例。
         * @param[in] anchor 人体框内的计数定位点，默认取中心。
         * @param[in] region_id 日志和画面中的区域标识，可留空。
         */
        explicit RoiOccupancy(
            const std::vector<cv::Point2f> &normalized_roi,
            std::ostream *const log = nullptr,
            const detect_utils::BoxAnchor anchor = {},
            const std::string_view region_id = {});

        /**
         * @brief 查询区域人数检测是否启用。
         * @return 配置了通道区域时返回 true，区域为空时返回 false。
         */
        bool enabled() const;

        /**
         * @brief 统计静态图像的通道人数，并向配置的日志流写入人数和告警状态。
         * @param[in] image_size 原图尺寸，宽和高均为正数。
         * @param[in] boxes 当前图像中以原图像素坐标表示的检测框。
         * @return 当前图像的区域占用结果，满足告警条件时 is_new_alarm() 为 true。
         *         Track ID 列表为空。禁用时返回 `std::nullopt`。
         */
        std::optional<OccupancyResult> detect_image(
            const cv::Size image_size,
            const std::vector<Global::YoloDetectBox> &boxes) const;

        /**
         * @brief 统计普通视频的当前帧人数，并向配置的日志流记录告警开始或解除的帧。
         * @param[in] image_size 原始视频帧尺寸，宽和高均为正数。
         * @param[in] boxes 当前帧中以原图像素坐标表示的检测框。
         * @param[in] frame_number 当前帧在输入视频中的序号，从 1 开始。
         * @return 当前帧的区域占用结果，从正常状态切换到告警状态时 is_new_alarm() 为 true。
         *         Track ID 列表为空。禁用时返回 `std::nullopt`。
         */
        std::optional<OccupancyResult> detect_video_frame(
            const cv::Size image_size,
            const std::vector<Global::YoloDetectBox> &boxes,
            const int frame_number);

        /**
         * @brief 统计跟踪视频的当前帧人数和 Track ID。
         * @details 每组达到告警条件的 Track ID 在同一实例中只产生一次新告警；提供日志流时记录该帧。
         * @param[in] image_size 原始视频帧尺寸，宽和高均为正数。
         * @param[in] track_boxes 当前帧中已确认的跟踪框，使用原图像素坐标。ID 为 0 的框不参与计数。
         * @param[in] frame_number 当前帧在输入视频中的序号，从 1 开始。
         * @param[in] timestamp_seconds 取帧时的单调时间戳，单位为秒。人数检测按帧计算，此参数用于统一跟踪入口。
         * @return 当前帧人数、排序去重后的 Track ID 及首次告警标志（通过 is_new_alarm() 查询）。
         *         禁用时返回 `std::nullopt`。
         */
        std::optional<OccupancyResult> detect_tracked_frame(
            const cv::Size image_size,
            const std::vector<Global::YoloDetectBox> &track_boxes,
            const int frame_number,
            const double timestamp_seconds = 0.0);

        /**
         * @brief 在右上角绘制人数、Track ID、新告警数量和持续告警状态，并按告警状态着色通道轮廓。
         * @param[in,out] image 待绘制的图像，尺寸须与检测时的原图一致。
         * @param[in] result 本实例为该图像返回的占用结果。
         * @param[in] label_y 右上角标签距画面顶部的像素偏移。
         */
        void draw_occupancy(
            cv::Mat &image,
            const OccupancyResult &result,
            const int label_y = 0) const;

    private:
        /**
         * @brief 统计原始检测框的通道人数。调用前须确认检测器已启用。
         * @param[in] image_size 原图尺寸，宽和高均为正数。
         * @param[in] boxes 当前图像中以原图像素坐标表示的检测框。
         * @return 区域人数结果，Track ID 列表为空。
         */
        OccupancyResult count_detected_people(
            const cv::Size image_size,
            const std::vector<Global::YoloDetectBox> &boxes) const;

        RoiOccupancyConfig config_; ///< 当前通道的区域与定位点配置。
        std::ostream *log_; ///< 可选的告警日志流。
        std::string region_prefix_; ///< 日志与状态标签的区域标识前缀。
        bool previous_alarm_ = false;                          ///< 普通视频上一帧的告警状态。
        std::set<std::vector<std::uint64_t>> reported_groups_; ///< 已产生告警的有序 Track ID 组合。
    };
}

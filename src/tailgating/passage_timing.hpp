#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <opencv2/core.hpp>
#include "utils/box_anchor.hpp"

namespace Global
{
    struct YoloDetectBox;
}

namespace tailgating
{
    /// 可作为通行时间差参考的事件。
    enum class PassageEvent { roi_enter, entry_cross, pass_cross, exit_cross, roi_exit, count };

    using PassageLine = std::array<cv::Point2d, 2>;

    /// 比较前后两次通行会话的参考事件。
    struct PassageTimeRule
    {
        std::string name;
        PassageEvent previous_event;
        PassageEvent current_event;
        double min_interval; ///< 小于此秒数时命中。
    };

    /**
     * @brief 单个通道的时间差检测配置。
     * @details 几何位置使用原图归一化坐标，时间使用秒。规则列表只包含启用项。
     */
    struct PassageTimingConfig
    {
        std::vector<cv::Point2f> tracking_roi;
        PassageLine passage_axis;
        std::map<PassageEvent, PassageLine> lines;
        std::vector<PassageTimeRule> rules;
        bool require_all = false;
        double history_duration = 10.0;
        double max_sample_gap = 0.5;
        detect_utils::BoxAnchor anchor; ///< 进区、过线和出区共用的人体框定位点。
    };

    /// 一条命中的时间差规则及其参考事件时间。
    struct PassageTimeMatch
    {
        std::string rule_name;
        double previous_seconds;
        double current_seconds;

        /// 返回后人事件时间减去前人事件时间。
        double interval_seconds() const { return this->current_seconds - this->previous_seconds; }
    };

    /// 一对独立通行会话的疑似尾随候选。
    struct PassageTimingCandidate
    {
        std::uint64_t previous_session_id;
        std::uint64_t current_session_id;
        std::uint64_t previous_track_id;
        std::uint64_t current_track_id;
        std::vector<PassageTimeMatch> matches;
    };

    /// 当前帧的通行时间差检测结果。
    struct PassageTimingResult
    {
        std::size_t people_count = 0; ///< 定位点在观测区内或边界上的已确认人数。
        std::vector<PassageTimingCandidate> candidates; ///< 本帧首次命中的候选。
        std::vector<std::uint64_t> track_ids; ///< 按 ID 升序排列的本帧区内人员。
        std::vector<std::uint64_t> active_alarm_track_ids; ///< 仍处于通道告警状态的人员 ID，包含短暂丢失的轨迹，按 ID 升序排列。

        /**
         * @brief 查询当前是否存在持续告警或本帧新告警。
         * @retval true 本帧产生新候选，或已有候选涉及的人员仍在观测区内或短暂丢失。
         * @retval false 本帧没有新候选，且此前告警涉及的人员均已离区或观测超时。
         * @note 对外上报一次性的新告警应使用 is_new_alarm()。
         */
        bool is_alarm_active() const { return this->is_new_alarm() || !this->active_alarm_track_ids.empty(); }

        /**
         * @brief 查询本帧是否产生新的、经过会话去重的候选告警。
         * @retval true 本帧至少产生一个新候选，可对外上报。
         * @retval false 本帧没有新候选。
         */
        bool is_new_alarm() const { return !this->candidates.empty(); }
    };

    /**
     * @brief 从已确认的人体轨迹提取通行事件，并按时间差生成疑似尾随候选。
     * @details 每段视频的每个区域创建一个实例。检测结果可直接使用，也可传给绘制接口。
     */
    class PassageTiming
    {
    public:
        static constexpr std::string_view method_name = "passage_timing"; ///< JSON 配置中的方法名。
        using Result = PassageTimingResult; ///< 当前帧的检测结果类型。

        /**
         * @brief 创建单通道检测器。
         * @param[in] config 已校验的通道几何和时间差规则。
         * @param[in,out] log 可选日志流，其生命周期须覆盖本实例。
         * @param[in] region_id 日志和画面中的区域标识，可留空。
         */
        explicit PassageTiming(
            PassageTimingConfig config,
            std::ostream *const log = nullptr,
            const std::string_view region_id = {});

        /**
         * @brief 查询通行时间差检测是否启用。
         * @return 配置了观测区域时返回 true，区域为空时返回 false。
         */
        bool enabled() const;

        /**
         * @brief 处理跟踪视频的一帧并记录新候选。
         * @param[in] image_size 原图尺寸，宽和高至少为两个像素。
         * @param[in] track_boxes 当前帧已确认的跟踪框，使用原图像素坐标。
         * @param[in] frame_number 当前帧在输入视频中的序号，从 1 开始。
         * @param[in] timestamp_seconds 取帧时的单调时间戳，单位为秒，须逐帧严格递增。
         * @return 当前帧的检测结果，包含持续告警状态，每对会话最多返回一次新候选；禁用时返回 `std::nullopt`。
         * @throws std::invalid_argument 原图尺寸或时间戳无效。
         */
        std::optional<PassageTimingResult> detect_tracked_frame(
            const cv::Size image_size,
            const std::vector<Global::YoloDetectBox> &track_boxes,
            const int frame_number,
            const double timestamp_seconds);

        /**
         * @brief 绘制通道几何，并在右上角显示当前帧的人数、Track ID、新候选数和持续告警状态。
         * @param[in,out] image 待叠加的原图。
         * @param[in] result 本实例为该帧返回的检测结果。
         * @param[in] label_y 右上角标签距画面顶部的像素偏移。
         */
        void draw_occupancy(
            cv::Mat &image,
            const PassageTimingResult &result,
            const int label_y = 0) const;

    private:
        /**
         * @brief 处理当前帧，更新通行会话并生成新候选。
         * @details 调用前须确认检测器已启用。
         * @param[in] image_size 原图尺寸，宽和高至少为两个像素。
         * @param[in] track_boxes 当前帧在原图像素坐标中的已确认跟踪框。
         * @param[in] timestamp_seconds 取到当前帧时的单调时间戳，单位为秒，须逐帧严格递增。
         * @return 观测区内的当前人数、人员 Track ID、本帧首次命中的候选及持续告警人员 ID。
         * @throws std::invalid_argument 原图尺寸无效或时间戳无效及未递增。
         */
        PassageTimingResult process_tracked_frame(
            const cv::Size image_size,
            const std::vector<Global::YoloDetectBox> &track_boxes,
            const double timestamp_seconds);

        using EventTimes = std::array<std::optional<double>, static_cast<std::size_t>(PassageEvent::count)>;
        using SessionPair = std::pair<std::uint64_t, std::uint64_t>;

        /// 同一轨迹的最近一次观察。
        struct Observation
        {
            cv::Point2d point;
            double seconds;
            bool inside_roi; ///< 定位点是否在观测区内或边界上。
            std::uint64_t session_id = 0;
            bool alarm_active = false; ///< 本次在区内的轨迹已命中过候选，离区或观测超时后解除。
        };

        /// 可供后续帧匹配的单次通行事件。
        struct Session
        {
            std::uint64_t track_id;
            double last_event_seconds;
            EventTimes events{};
        };

        /**
         * @brief 从相邻观测中提取已证实的通行事件。
         * @param[in] previous 上一次观测。
         * @param[in] current 本次观测。
         * @param[in] pixel_scale 用于将归一化位移转换为像素位移的比例。
         * @return 各参考事件的插值时刻，未观察到的事件为空。
         */
        EventTimes observe_events(
            const Observation &previous,
            const Observation &current,
            const cv::Point2d &pixel_scale) const;

        /**
         * @brief 按各规则的当前参考事件顺序匹配相邻会话。
         * @param[in] timestamp_seconds 当前帧的时间戳。
         * @return 通过规则融合且此前尚未报告的候选。
         */
        std::vector<PassageTimingCandidate> match_candidates(const double timestamp_seconds);

        /// 当前通道的几何、时间差规则和观测窗口配置。
        PassageTimingConfig config_;
        std::ostream *log_; ///< 可选的候选告警日志流。
        std::string region_prefix_; ///< 日志与状态标签的区域标识前缀。

        /// 按 Track ID 保存最近一次观测，用于和下一次观测判断过线。超过最大观测间隔后清理。
        std::map<std::uint64_t, Observation> observations_;

        /// 按会话 ID 保存单次通行的事件时间。人员离开后仍可在历史窗口内参与匹配。
        std::map<std::uint64_t, Session> sessions_;

        /// 已输出候选的有序会话对，按前方、后方会话 ID 去重。
        std::set<SessionPair> reported_pairs_;

        /// 下一个待分配的会话 ID，从 1 递增。0 表示观测尚未关联会话。
        std::uint64_t next_session_id_ = 1;

        /// 最近一帧通过校验的时间戳，单位为秒。首次取帧前为空，用于校验后续时间戳严格递增。
        std::optional<double> last_timestamp_;
    };
}

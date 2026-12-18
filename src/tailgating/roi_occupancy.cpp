#include "tailgating/roi_occupancy.hpp"
#include "tailgating/track_id_format.hpp"

#include <algorithm>
#include <ostream>
#include <string>
#include <utility>
#include <opencv2/imgproc.hpp>
#include "global_vars.hpp"
#include "utils/cv_math.hpp"
#include "utils/image_drawing.hpp"
#include "utils/point_polygon_test.hpp"

namespace tailgating
{
    namespace
    {
        constexpr std::size_t minimum_people = 2;

        /**
         * @brief 将归一化的通道多边形转换为原图像素坐标。
         * @param[in] image_size 原图尺寸，宽和高均为正数。
         * @param[in] normalized_roi 沿边界排列的归一化顶点，坐标分量在 [0, 1] 内。
         * @return 按输入顺序排列的整数像素顶点。
         * @note 归一化坐标 1.0 映射到对应维度的最后一个像素。
         */
        std::vector<cv::Point> gate_polygon(
            const cv::Size image_size,
            const std::vector<cv::Point2f> &normalized_roi)
        {
            std::vector<cv::Point> polygon;
            polygon.reserve(normalized_roi.size());
            for (const auto &point : normalized_roi)
            {
                polygon.push_back(detect_utils::normalized_to_pixel(point, image_size));
            }
            return polygon;
        }

        /**
         * @brief 判断一个检测框是否应计入通道人数。
         * @param[in] box 以原图像素坐标表示的目标检测框。
         * @param[in] polygon 通道多边形的像素顶点。
         * @param[in] anchor 人体框内的计数定位点。
         * @retval true 检测框类别为 `person`，且定位点位于多边形内或边界上。
         * @retval false 检测框属于其他类别，或定位点位于多边形外。
         */
        bool person_in_gate(
            const Global::YoloDetectBox &box,
            const std::vector<cv::Point> &polygon,
            const detect_utils::BoxAnchor anchor)
        {
            return box.class_name == "person" && detect_utils::box_polygon_test(box, polygon, anchor) >= 0;
        }
    }

    OccupancyResult::OccupancyResult(
        const std::size_t people_count,
        std::vector<std::uint64_t> track_ids,
        const bool new_alarm)
        : people_count(people_count), track_ids(std::move(track_ids)), new_alarm_(new_alarm)
    {
    }

    bool OccupancyResult::is_alarm_active() const
    {
        return this->people_count >= minimum_people;
    }

    bool OccupancyResult::is_new_alarm() const
    {
        return this->new_alarm_;
    }

    RoiOccupancy::RoiOccupancy(
        RoiOccupancyConfig config,
        std::ostream *const log,
        const std::string_view region_id)
        : config_(std::move(config)), log_(log),
          region_prefix_(region_id.empty() ? "" : "[" + std::string(region_id) + "] ")
    {
    }

    RoiOccupancy::RoiOccupancy(
        const std::vector<cv::Point2f> &normalized_roi,
        std::ostream *const log,
        const detect_utils::BoxAnchor anchor,
        const std::string_view region_id)
        : RoiOccupancy(RoiOccupancyConfig{normalized_roi, anchor}, log, region_id)
    {
    }

    bool RoiOccupancy::enabled() const
    {
        return !this->config_.roi.empty();
    }

    OccupancyResult RoiOccupancy::count_detected_people(
        const cv::Size image_size,
        const std::vector<Global::YoloDetectBox> &boxes) const
    {
        const auto polygon = gate_polygon(image_size, this->config_.roi);
        OccupancyResult result;
        result.people_count = static_cast<std::size_t>(std::count_if(boxes.begin(), boxes.end(), [&](const auto &box) {
            return person_in_gate(box, polygon, this->config_.anchor);
        }));
        return result;
    }

    std::optional<OccupancyResult> RoiOccupancy::detect_image(
        const cv::Size image_size,
        const std::vector<Global::YoloDetectBox> &boxes) const
    {
        if (!enabled())
        {
            return std::nullopt;
        }

        auto result = count_detected_people(image_size, boxes);
        result.new_alarm_ = result.is_alarm_active();
        if (this->log_)
        {
            *this->log_ << this->region_prefix_ << "People in gate: " << result.people_count
                        << ", tailgating: " << (result.is_alarm_active() ? "ALARM" : "clear") << '\n';
        }
        return result;
    }

    std::optional<OccupancyResult> RoiOccupancy::detect_video_frame(
        const cv::Size image_size,
        const std::vector<Global::YoloDetectBox> &boxes,
        const int frame_number)
    {
        if (!enabled())
        {
            return std::nullopt;
        }

        auto result = count_detected_people(image_size, boxes);
        const bool alarm = result.is_alarm_active();
        // 无日志流时也维护状态，确保调用方可以直接使用告警事件。
        const bool alarm_changed = alarm != this->previous_alarm_;
        result.new_alarm_ = alarm && alarm_changed;
        this->previous_alarm_ = alarm;
        if (this->log_ && alarm_changed)
        {
            *this->log_ << this->region_prefix_ << "Frame " << frame_number << ", people in gate: " << result.people_count
                        << ", tailgating: " << (alarm ? "ALARM" : "clear") << '\n';
        }
        return result;
    }

    std::optional<OccupancyResult> RoiOccupancy::detect_tracked_frame(
        const cv::Size image_size,
        const std::vector<Global::YoloDetectBox> &track_boxes,
        const int frame_number,
        const double /*timestamp_seconds*/)
    {
        if (!enabled())
        {
            return std::nullopt;
        }

        const auto polygon = gate_polygon(image_size, this->config_.roi);
        OccupancyResult result;
        auto &ids = result.track_ids;
        for (const auto &box : track_boxes)
        {
            if (box.track_id != 0 && person_in_gate(box, polygon, this->config_.anchor))
            {
                ids.push_back(box.track_id);
            }
        }
        // 先排序去重，同一人只计一次，同一组人的告警键不受跟踪器输出顺序影响。
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
        result.people_count = ids.size();

        // 同组 ID 重现时仍返回本帧人数，但只在首次达到告警条件时产生新事件。
        result.new_alarm_ = result.is_alarm_active() && this->reported_groups_.insert(ids).second;
        if (this->log_ && result.is_new_alarm())
        {
            *this->log_ << this->region_prefix_ << "Frame " << frame_number << ", people in gate: " << result.people_count
                        << ", tailgating: ALARM, track IDs: [" << format_track_ids(ids) << "]\n";
        }
        return result;
    }

    void RoiOccupancy::draw_occupancy(
        cv::Mat &image,
        const OccupancyResult &result,
        const int label_y) const
    {
        const bool alarm = result.is_alarm_active();
        const cv::Scalar color = alarm ? cv::Scalar(0, 0, 255) : cv::Scalar(0, 255, 0);
        const auto polygon = gate_polygon(image.size(), this->config_.roi);
        detect_utils::draw_closed_polygon(image, polygon, color, 2);
        if (!this->region_prefix_.empty() && !polygon.empty())
        {
            detect_utils::draw_geometry_label(
                image, this->region_prefix_, cv::boundingRect(polygon).tl() + cv::Point(0, -8), color, 1.0, 1, 4);
        }
        std::string label = this->region_prefix_;
        label += "Roi occupancy | People in ROI: " + std::to_string(result.people_count);
        if (!result.track_ids.empty())
        {
            label += " | Track IDs: [" + format_track_ids(result.track_ids) + "]";
        }
        label += " | Candidates: " + std::to_string(result.is_new_alarm() ? 1 : 0);
        if (alarm)
        {
            label += " | ALARM";
        }
        detect_utils::draw_top_right_label(image, label, color, label_y, 0.8, 2, 5);
    }
}

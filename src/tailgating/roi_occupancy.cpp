#include "tailgating/roi_occupancy.hpp"
#include "tailgating/track_id_format.hpp"

#include <algorithm>
#include <ostream>
#include <string>
#include <opencv2/imgproc.hpp>
#include "global_vars.hpp"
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
            cv::Size image_size,
            const std::vector<cv::Point2f> &normalized_roi)
        {
            std::vector<cv::Point> polygon;
            polygon.reserve(normalized_roi.size());
            for (const auto &point : normalized_roi)
            {
                polygon.emplace_back(cvRound(point.x * (image_size.width - 1)), cvRound(point.y * (image_size.height - 1)));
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
            const Global::YoloDetectBox &box, const std::vector<cv::Point> &polygon, detect_utils::BoxAnchor anchor)
        {
            return box.class_name == "person" && detect_utils::box_polygon_test(box, polygon, anchor) >= 0;
        }
    }

    bool OccupancyResult::alarm_active() const
    {
        return this->people_count >= minimum_people;
    }

    RoiOccupancy::RoiOccupancy(
        const std::vector<cv::Point2f> &normalized_roi, std::ostream *log, detect_utils::BoxAnchor anchor,
        std::string_view region_id)
        : normalized_roi_(normalized_roi), anchor_(anchor), log_(log),
          region_prefix_(region_id.empty() ? "" : "[" + std::string(region_id) + "] ")
    {
    }

    bool RoiOccupancy::enabled() const
    {
        return !this->normalized_roi_.empty();
    }

    OccupancyResult RoiOccupancy::count_detected_people(
        cv::Size image_size,
        const std::vector<Global::YoloDetectBox> &boxes) const
    {
        const auto polygon = gate_polygon(image_size, this->normalized_roi_);
        OccupancyResult result;
        result.people_count = static_cast<std::size_t>(std::count_if(boxes.begin(), boxes.end(), [&](const auto &box) {
            return person_in_gate(box, polygon, this->anchor_);
        }));
        return result;
    }

    std::optional<OccupancyResult> RoiOccupancy::detect_image(
        cv::Size image_size, const std::vector<Global::YoloDetectBox> &boxes) const
    {
        if (!enabled())
        {
            return std::nullopt;
        }

        auto result = count_detected_people(image_size, boxes);
        if (this->log_)
        {
            *this->log_ << this->region_prefix_ << "People in gate: " << result.people_count
                        << ", tailgating: " << (result.alarm_active() ? "ALARM" : "clear") << '\n';
        }
        return result;
    }

    std::optional<OccupancyResult> RoiOccupancy::detect_video_frame(
        cv::Size image_size,
        const std::vector<Global::YoloDetectBox> &boxes,
        const int frame_number)
    {
        if (!enabled())
        {
            return std::nullopt;
        }

        auto result = count_detected_people(image_size, boxes);
        const bool alarm = result.alarm_active();
        // 每帧都返回实际占用情况，日志只在报警或解除时写入。
        if (this->log_ && alarm != this->previous_alarm_)
        {
            *this->log_ << this->region_prefix_ << "Frame " << frame_number << ", people in gate: " << result.people_count
                        << ", tailgating: " << (alarm ? "ALARM" : "clear") << '\n';
            this->previous_alarm_ = alarm;
        }
        return result;
    }

    std::optional<OccupancyResult> RoiOccupancy::detect_tracked_frame(
        cv::Size image_size,
        const std::vector<Global::YoloDetectBox> &track_boxes,
        const int frame_number)
    {
        if (!enabled())
        {
            return std::nullopt;
        }

        const auto polygon = gate_polygon(image_size, this->normalized_roi_);
        OccupancyResult result;
        auto &ids = result.track_ids;
        for (const auto &box : track_boxes)
        {
            if (box.track_id != 0 && person_in_gate(box, polygon, this->anchor_))
            {
                ids.push_back(box.track_id);
            }
        }
        // 先排序去重，同一人只计一次，同一组人的告警键不受跟踪器输出顺序影响。
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
        result.people_count = ids.size();

        // 同组 ID 重现时仍返回本帧结果，仅抑制重复的告警日志。
        if (this->log_ && result.alarm_active() && this->reported_groups_.insert(ids).second)
        {
            *this->log_ << this->region_prefix_ << "Frame " << frame_number << ", people in gate: " << result.people_count
                        << ", tailgating: ALARM, track IDs: [" << format_track_ids(ids) << "]\n";
        }
        return result;
    }

    void RoiOccupancy::draw_occupancy(cv::Mat &image, const OccupancyResult &result, int label_y) const
    {
        const bool alarm = result.alarm_active();
        const cv::Scalar color = alarm ? cv::Scalar(0, 0, 255) : cv::Scalar(0, 255, 0);
        const auto polygon = gate_polygon(image.size(), this->normalized_roi_);
        detect_utils::draw_closed_polygon(image, polygon, color, 3);
        if (!this->region_prefix_.empty() && !polygon.empty())
        {
            constexpr double scale = 0.55;
            const auto text_size = cv::getTextSize(this->region_prefix_, cv::FONT_HERSHEY_SIMPLEX, scale, 1, nullptr);
            const auto bounds = cv::boundingRect(polygon);
            const cv::Point origin(
                std::min(bounds.x, std::max(0, image.cols - text_size.width - 4)),
                std::max(bounds.y - 5, text_size.height + 4));
            cv::putText(image, this->region_prefix_, origin, cv::FONT_HERSHEY_SIMPLEX, scale, cv::Scalar(0, 0, 0), 3, cv::LINE_AA);
            cv::putText(image, this->region_prefix_, origin, cv::FONT_HERSHEY_SIMPLEX, scale, color, 1, cv::LINE_AA);
        }
        std::string label = this->region_prefix_;
        label += alarm ? "TAILGATING - " : "";
        label += "Roi occupancy | People in ROI: " + std::to_string(result.people_count);
        if (!result.track_ids.empty())
        {
            label += " | Track IDs: [" + format_track_ids(result.track_ids) + "]";
        }
        constexpr double default_font_scale = 0.8;
        constexpr int label_padding = 10;
        // Track ID 较多时先缩放，再用实际文字宽度计算右上角的起点。
        const int text_width = cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, default_font_scale, 2, nullptr).width;
        const double available_width = std::max(1, image.cols - 2 * label_padding);
        const double font_scale = default_font_scale * std::min(1.0, available_width / text_width);
        const auto label_size = cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, font_scale, 2, nullptr);
        const cv::Point label_origin(
            std::max(0, image.cols - label_padding - label_size.width),
            label_y + label_padding + label_size.height);
        cv::putText(image, label, label_origin, cv::FONT_HERSHEY_SIMPLEX, font_scale, cv::Scalar(0, 0, 0), 5, cv::LINE_AA);
        cv::putText(image, label, label_origin, cv::FONT_HERSHEY_SIMPLEX, font_scale, color, 2, cv::LINE_AA);
    }
}

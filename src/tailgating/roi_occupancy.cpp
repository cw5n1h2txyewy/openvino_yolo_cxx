#include "tailgating/roi_occupancy.hpp"

#include <algorithm>
#include <ostream>
#include <string>
#include <opencv2/imgproc.hpp>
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
         * @retval true 检测框类别为 `person`，且框中心位于多边形内或边界上。
         * @retval false 检测框属于其他类别，或框中心位于多边形外。
         */
        bool person_in_gate(const Global::YoloDetectBox &box, const std::vector<cv::Point> &polygon)
        {
            return box.class_name == "person" && detect_utils::box_polygon_test(box, polygon) >= 0;
        }

        /**
         * @brief 绘制通道轮廓和右上角占用标签。
         * @param[in,out] image 待叠加通道轮廓和标签的图像。
         * @param[in] polygon 通道多边形的像素顶点。
         * @param[in] result 当前帧的区域占用结果，用于显示人数和告警颜色。
         * @param[in] track_ids 已格式化的 Track ID 文本，空字符串表示省略 ID 字段。
         */
        void draw_gate_occupancy(
            cv::Mat &image,
            const std::vector<cv::Point> &polygon,
            const OccupancyResult &result,
            const std::string &track_ids = {})
        {
            const bool alarm = result.alarm_active();
            const cv::Scalar color = alarm ? cv::Scalar(0, 0, 255) : cv::Scalar(0, 255, 0);
            detect_utils::draw_closed_polygon(image, polygon, color, 3);
            std::string label = std::string(alarm ? "TAILGATING - " : "") + "People in gate: " + std::to_string(result.people_count);
            if (!track_ids.empty())
            {
                label += " | Track IDs: [" + track_ids + "]";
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
                label_padding + label_size.height);
            cv::putText(image, label, label_origin, cv::FONT_HERSHEY_SIMPLEX, font_scale, cv::Scalar(0, 0, 0), 5, cv::LINE_AA);
            cv::putText(image, label, label_origin, cv::FONT_HERSHEY_SIMPLEX, font_scale, color, 2, cv::LINE_AA);
        }
    }

    bool OccupancyResult::alarm_active() const
    {
        return people_count >= minimum_people;
    }

    RoiOccupancy::RoiOccupancy(const std::vector<cv::Point2f> &normalized_roi, std::ostream &log)
        : normalized_roi_(normalized_roi), log_(log)
    {
    }

    bool RoiOccupancy::enabled() const
    {
        return !this->normalized_roi_.empty();
    }

    OccupancyResult RoiOccupancy::draw_detected_occupancy(
        cv::Mat &image,
        const std::vector<Global::YoloDetectBox> &boxes) const
    {
        const auto polygon = gate_polygon(image.size(), this->normalized_roi_);
        OccupancyResult result;
        result.people_count = static_cast<std::size_t>(std::count_if(boxes.begin(), boxes.end(), [&](const auto &box) {
            return person_in_gate(box, polygon);
        }));
        draw_gate_occupancy(image, polygon, result);
        return result;
    }

    std::optional<OccupancyResult> RoiOccupancy::annotate_image(
        cv::Mat &image, const std::vector<Global::YoloDetectBox> &boxes) const
    {
        if (!enabled())
        {
            return std::nullopt;
        }

        auto result = draw_detected_occupancy(image, boxes);
        this->log_ << "People in gate: " << result.people_count
             << ", tailgating: " << (result.alarm_active() ? "ALARM" : "clear") << '\n';
        return result;
    }

    std::optional<OccupancyResult> RoiOccupancy::annotate_video_frame(
        cv::Mat &frame,
        const std::vector<Global::YoloDetectBox> &boxes,
        const int frame_number)
    {
        if (!enabled())
        {
            return std::nullopt;
        }

        auto result = draw_detected_occupancy(frame, boxes);
        const bool alarm = result.alarm_active();
        // 每帧都返回实际占用情况，日志只在报警或解除时写入。
        if (alarm != this->previous_alarm_)
        {
            this->log_ << "Frame " << frame_number << ", people in gate: " << result.people_count
                 << ", tailgating: " << (alarm ? "ALARM" : "clear") << '\n';
            this->previous_alarm_ = alarm;
        }
        return result;
    }

    std::optional<OccupancyResult> RoiOccupancy::annotate_tracked_frame(
        cv::Mat &frame,
        const std::vector<Global::YoloDetectBox> &track_boxes,
        const int frame_number)
    {
        if (!enabled())
        {
            return std::nullopt;
        }

        const auto polygon = gate_polygon(frame.size(), this->normalized_roi_);
        OccupancyResult result;
        auto &ids = result.track_ids;
        for (const auto &box : track_boxes)
        {
            if (box.track_id != 0 && person_in_gate(box, polygon))
            {
                ids.push_back(box.track_id);
            }
        }
        // 先排序去重，同一人只计一次，同一组人的告警键不受跟踪器输出顺序影响。
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
        result.people_count = ids.size();

        std::string track_ids;
        for (const auto id : ids)
        {
            if (!track_ids.empty())
            {
                track_ids += ", ";
            }
            track_ids += std::to_string(id);
        }
        draw_gate_occupancy(frame, polygon, result, track_ids);
        // 同组 ID 重现时仍返回本帧结果，仅抑制重复的告警日志。
        if (result.alarm_active() && this->reported_groups_.insert(ids).second)
        {
            this->log_ << "Frame " << frame_number << ", people in gate: " << result.people_count
                 << ", tailgating: ALARM, track IDs: [" << track_ids << "]\n";
        }
        return result;
    }
}

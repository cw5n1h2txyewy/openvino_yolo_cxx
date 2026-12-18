/**
 * @file passage_timing.cpp
 * @brief 根据人体轨迹的通行事件时间差生成疑似尾随候选。
 * @details 每帧用同一 Track ID 的相邻观测提取进区、过线和出区事件。
 *          事件按单次通行会话保存，再用配置中的规则比较相邻会话。
 *          时间以调用方传入的取帧时刻为基准，持续告警随涉事轨迹的离区或观测超时解除。
 */
#include "tailgating/passage_timing.hpp"
#include "tailgating/track_id_format.hpp"

#include <algorithm>
#include <cmath>
#include <ostream>
#include <stdexcept>
#include <opencv2/imgproc.hpp>
#include "global_vars.hpp"
#include "utils/cv_math.hpp"
#include "utils/image_drawing.hpp"
#include "utils/point_polygon_test.hpp"

namespace tailgating
{
    namespace
    {
        /**
         * @brief 从观测时刻插值得到交点时刻。
         * @param[in] previous_seconds 上一观测的时间戳，单位为秒。
         * @param[in] current_seconds 当前观测的时间戳，须大于上一时刻。
         * @param[in] fraction 交点沿轨迹线段的位置比例，范围为 [0, 1]。
         * @return 两次观测之间的事件时刻，比例为 0 或 1 时返回对应的端点时刻。
         */
        double interpolate_time(
            const double previous_seconds,
            const double current_seconds,
            const double fraction)
        {
            if (fraction == 1.0)
            {
                return current_seconds;
            }
            return std::min(current_seconds, previous_seconds + fraction * (current_seconds - previous_seconds));
        }

        /**
         * @brief 删除满足条件的观测、会话或已报告会话对。
         * @param[in,out] items 支持通过迭代器删除元素的关联容器。
         * @param[in] should_erase 删除条件，返回 true 时移除当前元素。
         */
        template <typename Container, typename Predicate>
        void erase_matching(
            Container &items,
            const Predicate &should_erase)
        {
            for (auto item = items.begin(); item != items.end();)
            {
                if (should_erase(*item))
                {
                    item = items.erase(item);
                }
                else
                {
                    ++item;
                }
            }
        }

        /**
         * @brief 求观测线段与有限参考线的交点比例。
         * @details 两次观测相对参考线的叉积是带符号的距离乘以同一个比例因子。
         *          沿观测线段线性插值，叉积为零的位置就是交点。
         * @param[in] line 参考线的两个端点。
         * @param[in] from 上一次观测位置。
         * @param[in] to 当前观测位置。
         * @return 交点沿观测线段的比例，平行或未相交时为空。
         */
        std::optional<double> crossing_fraction(
            const PassageLine &line,
            const cv::Point2d &from,
            const cv::Point2d &to)
        {
            const auto &a = line[0];
            const auto &b = line[1];
            const double from_side = detect_utils::cross(a, b, from);
            const double to_side = detect_utils::cross(a, b, to);
            if (from_side == to_side)
            {
                return std::nullopt;
            }
            // 令 (1 - fraction) * from_side + fraction * to_side = 0，解出交点比例。
            const double fraction = from_side / (from_side - to_side);
            if (fraction < 0.0 || fraction > 1.0)
            {
                return std::nullopt;
            }

            // 检查有限线段的端点范围，避免把穿越延长线当作过线。
            const auto edge = b - a;
            const auto relative = from + (to - from) * fraction - a;
            const double along_edge = relative.dot(edge) / edge.dot(edge);
            if (along_edge < -1e-9 || along_edge > 1.0 + 1e-9)
            {
                return std::nullopt;
            }
            return fraction;
        }

        /**
         * @brief 查找从参考线上游到下游的实际穿线位置。
         * @param[in] line 归一化参考线。
         * @param[in] axis 从入口指向出口的通行轴。
         * @param[in] from 上一次观测位置。
         * @param[in] to 当前观测位置。
         * @param[in] pixel_scale 用于将归一化位移转换为像素位移的比例。
         * @return 正向穿线比例，反向、仅触线或未穿线时为空。
         */
        std::optional<double> forward_crossing(
            const PassageLine &line,
            const PassageLine &axis,
            const cv::Point2d &from,
            const cv::Point2d &to,
            const cv::Point2d &pixel_scale)
        {
            const auto direction = axis[1] - axis[0];
            const auto motion = to - from;
            const cv::Point2d pixel_direction{direction.x * pixel_scale.x, direction.y * pixel_scale.y};
            const cv::Point2d pixel_motion{motion.x * pixel_scale.x, motion.y * pixel_scale.y};
            // 用通行轴确定参考线的下游侧。交换参考线端点时，三个叉积同时反号。
            // 点积为正表示目标沿通行轴前进，侧别检查要求目标实际到达下游。
            const double downstream = (line[1] - line[0]).cross(direction);
            const double from_side = detect_utils::cross(line[0], line[1], from);
            const double to_side = detect_utils::cross(line[0], line[1], to);
            if (pixel_motion.dot(pixel_direction) <= 0.0 ||
                from_side * downstream > 0.0 || to_side * downstream <= 0.0)
            {
                return std::nullopt;
            }
            return crossing_fraction(line, from, to);
        }
    }

    PassageTiming::PassageTiming(
        PassageTimingConfig config,
        std::ostream *const log,
        const std::string_view region_id)
        : config_(std::move(config)), log_(log),
          region_prefix_(region_id.empty() ? "" : "[" + std::string(region_id) + "] ")
    {
    }

    bool PassageTiming::enabled() const
    {
        return !this->config_.tracking_roi.empty();
    }

    PassageTiming::EventTimes PassageTiming::observe_events(
        const Observation &previous,
        const Observation &current,
        const cv::Point2d &pixel_scale) const
    {
        EventTimes events{};
        const auto &roi = this->config_.tracking_roi;

        // roi_enter 由区域外到区域内的变化触发，适用于从任意一条边进入。
        if (!previous.inside_roi && current.inside_roi)
        {
            std::optional<double> entry;
            for (std::size_t index = 0; index < roi.size(); ++index)
            {
                const PassageLine edge{roi[index], roi[(index + 1) % roi.size()]};
                if (const auto crossing = crossing_fraction(edge, previous.point, current.point))
                {
                    // 若轨迹线段多次切入凹多边形，采用进入当前所在部分的交点。
                    if (!entry || *crossing > *entry)
                    {
                        entry = crossing;
                    }
                }
            }
            if (entry)
            {
                events[static_cast<std::size_t>(PassageEvent::roi_enter)] =
                    interpolate_time(previous.seconds, current.seconds, *entry);
            }
        }

        // 判断是否过线
        for (const auto &[event, line] : this->config_.lines)
        {
            // roi_exit 同时需要跨出观测区和正向穿过指定的出口边。
            if (event == PassageEvent::roi_exit && (!previous.inside_roi || current.inside_roi))
            {
                continue;
            }
            if (const auto crossing = forward_crossing(
                    line, this->config_.passage_axis, previous.point, current.point, pixel_scale))
            {
                const auto point = previous.point + (current.point - previous.point) * *crossing;
                if (event == PassageEvent::roi_exit || cv::pointPolygonTest(roi, point, true) >= -1e-6)
                {
                    // 以交点比例插值取帧时间，交点位于轨迹中点时取两帧时刻的平均值。
                    events[static_cast<std::size_t>(event)] =
                        interpolate_time(previous.seconds, current.seconds, *crossing);
                }
            }
        }
        return events;
    }

    std::vector<PassageTimingCandidate> PassageTiming::match_candidates(const double timestamp_seconds)
    {
        std::map<SessionPair, std::vector<PassageTimeMatch>> matches;
        const double oldest = timestamp_seconds - this->config_.history_duration;
        for (const auto &rule : this->config_.rules)
        {
            const auto previous_index = static_cast<std::size_t>(rule.previous_event);
            const auto current_index = static_cast<std::size_t>(rule.current_event);
            // 用规则的 current_event 建立通行顺序，时间相同则按会话 ID 排序。
            // 例如 L3–L2 规则先按各人的 L2 时刻排序，再比较前人的 L3 和后人的 L2。
            std::vector<std::pair<double, std::uint64_t>> ordered;
            for (const auto &[id, session] : this->sessions_)
            {
                const auto &time = session.events[current_index];
                if (time && *time >= oldest)
                {
                    ordered.emplace_back(*time, id);
                }
            }
            std::sort(ordered.begin(), ordered.end());

            for (std::size_t index = 1; index < ordered.size(); ++index)
            {
                const auto previous_id = ordered[index - 1].second;
                const auto [current_time, current_id] = ordered[index];
                const auto &previous = this->sessions_.at(previous_id);
                const auto &previous_time = previous.events[previous_index];
                // 两个参考事件齐全后才比较。L3–L2 得到负值时，后人过 L2 时前人还没过 L3。
                // 命中条件是后人的时刻减去前人的时刻，严格小于这条规则的阈值。
                if (previous.track_id != this->sessions_.at(current_id).track_id &&
                    previous_time && *previous_time >= oldest &&
                    current_time - *previous_time < rule.min_interval)
                {
                    matches[{previous_id, current_id}].push_back({rule.name, *previous_time, current_time});
                }
            }
        }

        std::vector<PassageTimingCandidate> candidates;
        for (auto &[pair, evidence] : matches)
        {
            // 多条规则可为同一对会话累计证据。any 有一条即命中，all 等待全部规则命中。
            // 以会话 ID 对去重，让日志只记录该次通行组合的首次命中。
            if ((!this->config_.require_all || evidence.size() == this->config_.rules.size()) &&
                this->reported_pairs_.insert(pair).second)
            {
                const auto [previous, current] = pair;
                candidates.push_back({previous, current, this->sessions_.at(previous).track_id,
                                      this->sessions_.at(current).track_id, std::move(evidence)});
            }
        }
        return candidates;
    }

    std::optional<PassageTimingResult> PassageTiming::detect_tracked_frame(
        const cv::Size image_size,
        const std::vector<Global::YoloDetectBox> &track_boxes,
        const int frame_number,
        const double timestamp_seconds)
    {
        if (!enabled())
        {
            return std::nullopt;
        }

        auto result = this->process_tracked_frame(image_size, track_boxes, timestamp_seconds);
        if (this->log_)
        {
            for (const auto &candidate : result.candidates)
            {
                *this->log_ << this->region_prefix_ << "Frame " << frame_number
                            << ", tailgating: CANDIDATE, track IDs: ["
                            << candidate.previous_track_id << ", " << candidate.current_track_id << "]";
                for (const auto &match : candidate.matches)
                {
                    *this->log_ << ", " << match.rule_name << ": " << match.interval_seconds() << " s";
                }
                *this->log_ << '\n';
            }
        }
        return result;
    }

    PassageTimingResult PassageTiming::process_tracked_frame(
        const cv::Size image_size,
        const std::vector<Global::YoloDetectBox> &track_boxes,
        const double timestamp_seconds)
    {
        if (image_size.width < 2 || image_size.height < 2 || !std::isfinite(timestamp_seconds) ||
            timestamp_seconds < 0 || (this->last_timestamp_ && timestamp_seconds <= *this->last_timestamp_))
        {
            throw std::invalid_argument("Passage timing requires a valid frame size and increasing frame timestamps");
        }
        this->last_timestamp_ = timestamp_seconds;
        // 观测窗口限制用于插值的两点间隔。会话历史可保留已离开人员的事件供配对使用。
        erase_matching(this->observations_, [&](const auto &item) {
            return timestamp_seconds - item.second.seconds > this->config_.max_sample_gap;
        });
        erase_matching(this->sessions_, [&](const auto &item) {
            return timestamp_seconds - item.second.last_event_seconds > this->config_.history_duration;
        });
        erase_matching(this->reported_pairs_, [&](const auto &pair) {
            return this->sessions_.find(pair.first) == this->sessions_.end() ||
                   this->sessions_.find(pair.second) == this->sessions_.end();
        });

        const cv::Point2d pixel_scale{static_cast<double>(image_size.width - 1), static_cast<double>(image_size.height - 1)};
        const auto &roi = this->config_.tracking_roi;
        PassageTimingResult result;
        bool events_changed = false;
        for (const auto &box : track_boxes)
        {
            if (box.class_name != "person" || box.track_id == 0)
            {
                continue;
            }
            const auto anchor_point = detect_utils::box_anchor_point(box, this->config_.anchor);
            const cv::Point2d point{anchor_point.x / pixel_scale.x, anchor_point.y / pixel_scale.y};
            Observation current{point, timestamp_seconds, cv::pointPolygonTest(roi, point, false) >= 0};
            const auto [sample, first_observation] = this->observations_.try_emplace(box.track_id, current);
            auto &previous = sample->second;
            // 每个 Track ID 在同一帧只采样一次。首次观测可计入人数，下一次观测时才有轨迹线段。
            if (!first_observation && previous.seconds == timestamp_seconds)
            {
                continue;
            }
            if (current.inside_roi)
            {
                result.track_ids.push_back(box.track_id);
            }
            if (first_observation)
            {
                continue;
            }

            current.session_id = previous.session_id;
            // 已命中候选的人员继续留在区内时保持告警，离开后解除。
            current.alarm_active = previous.alarm_active && current.inside_roi;
            const auto events = observe_events(previous, current, pixel_scale);
            if (std::any_of(events.begin(), events.end(), [](const auto &time) { return time.has_value(); }))
            {
                // 首次观察到通行事件时分配会话 ID，同一 Track ID 可以参与多次通行。
                auto session_entry = this->sessions_.find(current.session_id);
                if (session_entry == this->sessions_.end())
                {
                    current.session_id = this->next_session_id_++;
                    session_entry = this->sessions_.emplace(current.session_id, Session{box.track_id, timestamp_seconds}).first;
                }
                auto &session = session_entry->second;
                for (std::size_t index = 0; index < events.size(); ++index)
                {
                    // 同一次通行只记录每个事件的首次命中，避免抖动重复累计。
                    if (events[index] && !session.events[index])
                    {
                        session.events[index] = events[index];
                        session.last_event_seconds = timestamp_seconds;
                        events_changed = true;
                    }
                }
            }
            if (!current.inside_roi)
            {
                // 离开区域后解除轨迹与本次会话的关联，历史事件仍可用于匹配后续人员。
                current.session_id = 0;
            }
            previous = current;
        }
        std::sort(result.track_ids.begin(), result.track_ids.end());
        result.people_count = result.track_ids.size();
        // 收齐同一帧内所有人的事件后再匹配，减少跟踪框遍历顺序对配对的影响。
        if (events_changed)
        {
            result.candidates = match_candidates(timestamp_seconds);
            const auto activate_alarm = [&](const std::uint64_t track_id, const std::uint64_t session_id) {
                const auto sample = this->observations_.find(track_id);
                // 历史会话也可匹配候选，但只有仍与该会话关联的区内轨迹才能保持告警。
                if (sample != this->observations_.end() && sample->second.inside_roi &&
                    sample->second.session_id == session_id)
                {
                    sample->second.alarm_active = true;
                }
            };
            for (const auto &candidate : result.candidates)
            {
                activate_alarm(candidate.previous_track_id, candidate.previous_session_id);
                activate_alarm(candidate.current_track_id, candidate.current_session_id);
            }
        }
        // 短暂丢失的轨迹仍在观测窗口内；超时后会随 observations_ 一起清理。
        for (const auto &[track_id, observation] : this->observations_)
        {
            if (observation.alarm_active)
            {
                result.active_alarm_track_ids.push_back(track_id);
            }
        }
        return result;
    }

    void PassageTiming::draw_occupancy(
        cv::Mat &image,
        const PassageTimingResult &result,
        const int label_y) const
    {
        const auto pixel = [image_size = image.size()](const cv::Point2d &point) {
            return detect_utils::normalized_to_pixel(point, image_size);
        };
        std::vector<cv::Point> roi;
        roi.reserve(this->config_.tracking_roi.size());
        for (const auto &point : this->config_.tracking_roi)
        {
            roi.push_back(pixel(point));
        }
        const bool alarm = result.is_alarm_active();
        const cv::Scalar color = alarm ? cv::Scalar(0, 0, 255) : cv::Scalar(0, 200, 255);
        detect_utils::draw_closed_polygon(image, roi, color, 2);
        const auto &prefix = this->region_prefix_;
        const double geometry_label_scale = std::clamp(image.cols / 1600.0, 0.48, 0.85);
        detect_utils::draw_geometry_label(
            image, prefix + "tracking_roi", cv::boundingRect(roi).tl() + cv::Point(0, -8), color, geometry_label_scale, 1, 4);

        const auto axis_start = pixel(this->config_.passage_axis[0]);
        const auto axis_end = pixel(this->config_.passage_axis[1]);
        const cv::Scalar axis_color(255, 170, 245);
        cv::arrowedLine(image, axis_start, axis_end, axis_color, 2, cv::LINE_AA, 0, 0.08);
        detect_utils::draw_geometry_label(
            image, "passage_axis", (axis_start + axis_end) / 2 + cv::Point(8, -5), axis_color, geometry_label_scale, 1, 4);

        /// 参考线的事件、显示名称和绘制颜色。
        struct LineStyle
        {
            PassageEvent event;
            const char *label;
            cv::Scalar color;
        };
        const std::array<LineStyle, 4> reference_lines{{
            {PassageEvent::entry_cross, "L1 entry", {255, 225, 70}},
            {PassageEvent::pass_cross, "L2 pass", {50, 180, 255}},
            {PassageEvent::exit_cross, "L3 exit", {100, 255, 100}},
            {PassageEvent::roi_exit, "roi_exit_edge", {255, 150, 110}},
        }};
        for (const auto &[event, label, line_color] : reference_lines)
        {
            if (const auto line = this->config_.lines.find(event); line != this->config_.lines.end())
            {
                const auto start = pixel(line->second[0]);
                const auto end = pixel(line->second[1]);
                cv::line(image, start, end, line_color, 2, cv::LINE_AA);
                const auto right = start.x > end.x ? start : end;
                detect_utils::draw_geometry_label(image, label, right + cv::Point(8, 5), line_color, geometry_label_scale, 1, 4);
            }
        }
        std::string label = prefix + "Passage timing | People in ROI: " + std::to_string(result.people_count);
        if (!result.track_ids.empty())
        {
            label += " | Track IDs: [" + format_track_ids(result.track_ids) + "]";
        }
        label += " | Candidates: " + std::to_string(result.candidates.size());
        if (alarm)
        {
            label += " | ALARM";
        }
        detect_utils::draw_top_right_label(image, label, color, label_y, 0.8, 2, 5);
    }
}

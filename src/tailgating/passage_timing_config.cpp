#include "tailgating/passage_timing_config.hpp"
#include "tailgating/box_anchor_config.hpp"

#include <cmath>
#include <stdexcept>
#include <opencv2/imgproc.hpp>

namespace tailgating
{
    namespace
    {
        using Json = nlohmann::json;

        /** @brief 读取有限数值。
         *  @param[in] value 待解析的 JSON 值。
         *  @param[in] field 用于错误提示的字段名。
         *  @return 字段的有限数值。
         */
        double read_number(const Json &value, const char *field)
        {
            if (!value.is_number() || !std::isfinite(value.get<double>()))
            {
                throw std::invalid_argument(std::string(field) + " must be a finite number");
            }
            return value.get<double>();
        }

        /** @brief 读取原图归一化坐标。
         *  @param[in] value 表示 [x, y] 的 JSON 数组。
         *  @param[in] field 用于错误提示的字段名。
         *  @return 分量位于 [0, 1] 内的点。
         */
        cv::Point2d read_point(const Json &value, const char *field)
        {
            if (!value.is_array() || value.size() != 2)
            {
                throw std::invalid_argument(std::string(field) + " must contain [x, y] points");
            }
            const auto x = read_number(value.at(0), field);
            const auto y = read_number(value.at(1), field);
            if (x < 0.0 || x > 1.0 || y < 0.0 || y > 1.0)
            {
                throw std::invalid_argument(std::string(field) + " coordinates must be in [0, 1]");
            }
            return {x, y};
        }

        /** @brief 解析规则配置中的参考事件名称。
         *  @param[in] name 文档中的事件名称。
         *  @return 对应的通行事件。
         */
        PassageEvent event_from_name(const std::string &name)
        {
            if (name == "roi_enter") return PassageEvent::roi_enter;
            if (name == "entry_cross") return PassageEvent::entry_cross;
            if (name == "pass_cross") return PassageEvent::pass_cross;
            if (name == "exit_cross") return PassageEvent::exit_cross;
            if (name == "roi_exit") return PassageEvent::roi_exit;
            throw std::invalid_argument("Unknown time_detection event: " + name);
        }
    }

    PassageTimingConfig read_passage_timing_config(const nlohmann::json &config)
    {
        PassageTimingConfig result;
        result.anchor = read_box_anchor(config, PassageTiming::method_name);
        const auto &geometry = config.at("geometry");
        const auto &roi = geometry.at("tracking_roi");
        if (!roi.is_array() || roi.size() < 3)
        {
            throw std::invalid_argument("tailgating.passage_timing.geometry.tracking_roi must have at least three vertices");
        }
        for (const auto &vertex : roi)
        {
            result.tracking_roi.emplace_back(read_point(vertex, "tracking_roi"));
        }
        if (cv::contourArea(result.tracking_roi) == 0.0)
        {
            throw std::invalid_argument("tracking_roi must enclose a nonzero area");
        }

        const auto &axis = geometry.at("passage_axis");
        result.passage_axis = {read_point(axis.at("start"), "passage_axis"), read_point(axis.at("end"), "passage_axis")};
        const auto direction = result.passage_axis[1] - result.passage_axis[0];
        if (direction.dot(direction) <= 1e-12)
        {
            throw std::invalid_argument("passage_axis must have distinct start and end points");
        }

        const auto lines = geometry.value("lines", Json::object());
        if (!lines.is_object())
        {
            throw std::invalid_argument("tailgating.passage_timing.geometry.lines must be an object");
        }
        for (const auto &[event, name] : {
                 std::pair{PassageEvent::entry_cross, "entry"},
                 std::pair{PassageEvent::pass_cross, "pass"},
                 std::pair{PassageEvent::exit_cross, "exit"}})
        {
            if (const auto line = lines.find(name); line != lines.end())
            {
                if (!line->is_array() || line->size() != 2)
                {
                    throw std::invalid_argument(std::string("geometry.lines.") + name + " must contain two endpoints");
                }
                result.lines.emplace(event, PassageLine{read_point(line->at(0), name), read_point(line->at(1), name)});
            }
        }
        if (const auto exit_edge = geometry.find("roi_exit_edge"); exit_edge != geometry.end())
        {
            if (!exit_edge->is_number_integer() || exit_edge->get<double>() < 0 ||
                exit_edge->get<double>() >= static_cast<double>(roi.size()))
            {
                throw std::invalid_argument("roi_exit_edge must be a valid tracking_roi vertex index");
            }
            const auto index = exit_edge->get<std::size_t>();
            result.lines.emplace(PassageEvent::roi_exit,
                                 PassageLine{result.tracking_roi[index], result.tracking_roi[(index + 1) % roi.size()]});
        }
        for (const auto &[event, line] : result.lines)
        {
            if (std::abs((line[1] - line[0]).cross(direction)) <= 1e-9)
            {
                throw std::invalid_argument("Passage lines and the ROI exit edge must cross the passage direction");
            }
            for (const auto &point : line)
            {
                if (cv::pointPolygonTest(result.tracking_roi, point, true) < -1e-6)
                {
                    throw std::invalid_argument("Passage line endpoints must be within tracking_roi");
                }
            }
        }

        const auto trajectory = config.value("trajectory", Json::object());
        result.max_sample_gap = read_number(trajectory.value("max_sample_gap", Json(0.3)), "trajectory.max_sample_gap");
        const auto &timing = config.at("time_detection");
        result.history_duration = read_number(timing.value("history_duration", Json(10.0)), "time_detection.history_duration");
        if (result.max_sample_gap <= 0 || result.history_duration <= 0)
        {
            throw std::invalid_argument("max_sample_gap and history_duration must be positive");
        }
        const auto mode = timing.value("rule_mode", std::string("any"));
        if (mode != "any" && mode != "all")
        {
            throw std::invalid_argument("time_detection.rule_mode must be any or all");
        }
        result.require_all = mode == "all";
        if (!timing.value("enabled", true))
        {
            return result;
        }

        const auto &rules = timing.at("rules");
        if (!rules.is_array())
        {
            throw std::invalid_argument("time_detection.rules must be an array");
        }
        std::set<std::string> rule_names;
        for (const auto &rule : rules)
        {
            if (!rule.value("enabled", true))
            {
                continue;
            }
            auto name = rule.at("name").get<std::string>();
            if (name.empty() || !rule_names.insert(name).second)
            {
                throw std::invalid_argument("Enabled time_detection rules must have distinct, nonempty names");
            }
            const auto previous = event_from_name(rule.at("previous_event").get<std::string>());
            const auto current = event_from_name(rule.at("current_event").get<std::string>());
            for (const auto event : {previous, current})
            {
                if (event != PassageEvent::roi_enter && !result.lines.contains(event))
                {
                    throw std::invalid_argument("Missing reference line or roi_exit_edge for time_detection rule: " + name);
                }
            }
            result.rules.push_back({std::move(name), previous, current,
                                    read_number(rule.at("min_interval"), "time_detection.rules.min_interval")});
        }
        if (result.rules.empty())
        {
            throw std::invalid_argument("time_detection must contain at least one enabled rule");
        }
        return result;
    }
}

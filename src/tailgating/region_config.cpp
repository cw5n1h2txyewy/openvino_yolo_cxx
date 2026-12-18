#include "tailgating/region_config_json.hpp"

#include <optional>
#include <stdexcept>
#include <utility>
#include <opencv2/imgproc.hpp>
#include "tailgating/box_anchor_config.hpp"
#include "tailgating/passage_timing_config.hpp"

namespace tailgating
{
    namespace
    {
        RoiOccupancyConfig read_roi_occupancy_config(const nlohmann::json &config)
        {
            const auto &roi = config.at("roi");
            if (!roi.is_array() || roi.size() < 3)
            {
                throw std::invalid_argument("roi must have at least three vertices");
            }
            std::vector<cv::Point2f> vertices;
            vertices.reserve(roi.size());
            for (const auto &vertex : roi)
            {
                if (!vertex.is_array() || vertex.size() != 2 ||
                    !vertex[0].is_number() || !vertex[1].is_number())
                {
                    throw std::invalid_argument("Each roi vertex must be an [x, y] pair");
                }
                const auto x = vertex[0].get<double>();
                const auto y = vertex[1].get<double>();
                if (x < 0.0 || x > 1.0 || y < 0.0 || y > 1.0)
                {
                    throw std::invalid_argument("roi coordinates must be in [0, 1]");
                }
                vertices.emplace_back(static_cast<float>(x), static_cast<float>(y));
            }
            if (cv::contourArea(vertices) == 0.0)
            {
                throw std::invalid_argument("roi must enclose a nonzero area");
            }
            return {std::move(vertices), read_box_anchor(config)};
        }

        std::optional<RegionConfigs::mapped_type> read_region(const nlohmann::json &region, const std::string &path)
        {
            if (!region.is_object())
            {
                throw std::invalid_argument(path + " must be a configuration object");
            }
            if (const auto enabled = region.find("enabled"); enabled != region.end())
            {
                if (!enabled->is_boolean())
                {
                    throw std::invalid_argument(path + ".enabled must be a boolean");
                }
                if (!enabled->get<bool>())
                {
                    // 禁用区域无需读取方法参数，也不会参与后续检测器构造。
                    return std::nullopt;
                }
            }
            const auto method_field = region.find("method");
            if (method_field == region.end() || !method_field->is_string())
            {
                throw std::invalid_argument(path + ".method must be a string");
            }
            const auto &method = method_field->get_ref<const std::string &>();
            if (method != RoiOccupancy::method_name && method != PassageTiming::method_name)
            {
                throw std::invalid_argument(path + ".method must be roi_occupancy or passage_timing");
            }
            const auto settings = region.find(method);
            const auto settings_path = path + "." + method;
            if (settings == region.end() || !settings->is_object())
            {
                throw std::invalid_argument(settings_path + " must be a configuration object");
            }
            try
            {
                if (method == RoiOccupancy::method_name)
                {
                    return read_roi_occupancy_config(*settings);
                }
                return read_passage_timing_config(*settings);
            }
            catch (const std::exception &error)
            {
                throw std::invalid_argument(settings_path + ": " + error.what());
            }
        }
    }

    RegionConfigs read_region_configs(const nlohmann::json &config)
    {
        if (!config.is_object())
        {
            throw std::invalid_argument("tailgating must be an object");
        }

        RegionConfigs regions;
        // 旧格式的 method 是字段，多区域格式的每一项都是区域对象。
        if (const auto method = config.find("method"); method != config.end() && !method->is_object())
        {
            for (auto field = config.begin(); field != config.end(); ++field)
            {
                const auto &key = field.key();
                if (key != "method" && key != "enabled" &&
                    key != RoiOccupancy::method_name && key != PassageTiming::method_name)
                {
                    throw std::invalid_argument("tailgating cannot mix legacy method and named regions");
                }
            }
            if (auto settings = read_region(config, "tailgating"))
            {
                regions.emplace("default", std::move(*settings));
            }
            return regions;
        }

        for (const auto &[id, region] : config.items())
        {
            if (id.empty())
            {
                throw std::invalid_argument("tailgating region identifiers must be nonempty");
            }
            if (auto settings = read_region(region, "tailgating." + id))
            {
                regions.emplace(id, std::move(*settings));
            }
        }
        return regions;
    }
}

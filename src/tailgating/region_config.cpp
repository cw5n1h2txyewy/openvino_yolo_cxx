#include "tailgating/region_config_json.hpp"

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

        RegionConfigs::mapped_type read_region(const nlohmann::json &region, const std::string &path)
        {
            if (!region.is_object())
            {
                throw std::invalid_argument(path + " must be a configuration object");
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

        // 旧格式的 method 是字段，多区域格式的每一项都是区域对象。
        if (const auto method = config.find("method"); method != config.end() && !method->is_object())
        {
            for (auto field = config.begin(); field != config.end(); ++field)
            {
                const auto &key = field.key();
                if (key != "method" && key != RoiOccupancy::method_name && key != PassageTiming::method_name)
                {
                    throw std::invalid_argument("tailgating cannot mix legacy method and named regions");
                }
            }
            return {{"default", read_region(config, "tailgating")}};
        }

        RegionConfigs regions;
        for (const auto &[id, region] : config.items())
        {
            if (id.empty())
            {
                throw std::invalid_argument("tailgating region identifiers must be nonempty");
            }
            regions.emplace(id, read_region(region, "tailgating." + id));
        }
        return regions;
    }
}

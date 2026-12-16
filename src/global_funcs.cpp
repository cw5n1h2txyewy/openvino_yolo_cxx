#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <stdexcept>
#include <utility>
#include <opencv2/opencv.hpp>
#include <nlohmann/json.hpp>
#include "global_vars.hpp"
#include "global_funcs.hpp"
#include "tailgating/box_anchor_config.hpp"
#include "tailgating/roi_occupancy.hpp"
#include "tailgating/passage_timing_config.hpp"

namespace Global
{

    GereralConfig read_config(const std::string &config_path)
    {
        std::cout << "try read config from: " << config_path << std::endl;

        GereralConfig config = {};

        try
        {
            nlohmann::json j;
            std::ifstream ifs(config_path);
            ifs >> j;
            ifs.close();

            // 旧配置将检测字段放在顶层，新配置统一从 detect 读取。
            const auto detect_section = j.find("detect");
            const auto &detect = detect_section == j.end() ? j : *detect_section;
            if (!detect.is_object())
            {
                throw std::invalid_argument("Detection configuration must be a JSON object");
            }

            if (detect.contains("model_path"))
            {
                config.detect_config.model_path = detect["model_path"].get<std::string>();
                std::cout << "model_path: " << config.detect_config.model_path << std::endl;
            }
            if (detect.contains("imgsz"))
            {
                // [height, width]
                std::vector<int> imgsz = detect["imgsz"].get<std::vector<int>>();
                if (imgsz.size() == 2)
                {
                    config.detect_config.model_input_shape.width = imgsz[1];
                    config.detect_config.model_input_shape.height = imgsz[0];
                }
                std::cout << "imgsz height: " << config.detect_config.model_input_shape.height << ", width: " << config.detect_config.model_input_shape.width << std::endl;
            }
            if (detect.contains("conf_threshold"))
            {
                config.detect_config.conf_threshold = detect["conf_threshold"].get<float>();
                std::cout << "conf_threshold: " << config.detect_config.conf_threshold << std::endl;
            }
            if (detect.contains("nms_threshold"))
            {
                config.detect_config.nms_threshold = detect["nms_threshold"].get<float>();
                std::cout << "nms_threshold: " << config.detect_config.nms_threshold << std::endl;
            }
            if (detect.contains("names"))
            {
                config.detect_config.classes.clear();
                std::cout << "id2names: " << std::endl;
                for (const auto &item : detect["names"].items())
                {
                    int id = std::stoi(item.key());
                    std::string name = item.value().get<std::string>();
                    config.detect_config.classes[id] = name;
                    std::cout << "    id: " << id << ", name: " << name << std::endl;
                }
            }

            if (j.contains("track"))
            {
                auto t = j["track"];
                if (t.contains("max_time_lost"))
                {
                    config.track_config.max_time_lost = t["max_time_lost"].get<int>();
                    std::cout << "track max_time_lost: " << config.track_config.max_time_lost << std::endl;
                }
                if (t.contains("track_high_thresh"))
                {
                    config.track_config.track_high_thresh = t["track_high_thresh"].get<float>();
                    std::cout << "track track_high_thresh: " << config.track_config.track_high_thresh << std::endl;
                }
                if (t.contains("track_low_thresh"))
                {
                    config.track_config.track_low_thresh = t["track_low_thresh"].get<float>();
                    std::cout << "track track_low_thresh: " << config.track_config.track_low_thresh << std::endl;
                }
                if (t.contains("new_track_thresh"))
                {
                    config.track_config.new_track_thresh = t["new_track_thresh"].get<float>();
                    std::cout << "track new_track_thresh: " << config.track_config.new_track_thresh << std::endl;
                }
                if (t.contains("high_match_thresh"))
                {
                    config.track_config.high_match_thresh = t["high_match_thresh"].get<float>();
                    std::cout << "track high_match_thresh: " << config.track_config.high_match_thresh << std::endl;
                }
                if (t.contains("low_match_thresh"))
                {
                    config.track_config.low_match_thresh = t["low_match_thresh"].get<float>();
                    std::cout << "track low_match_thresh: " << config.track_config.low_match_thresh << std::endl;
                }
                if (t.contains("unconfirmed_match_thresh"))
                {
                    config.track_config.unconfirmed_match_thresh = t["unconfirmed_match_thresh"].get<float>();
                    std::cout << "track unconfirmed_match_thresh: " << config.track_config.unconfirmed_match_thresh << std::endl;
                }
                if (t.contains("min_hits"))
                {
                    config.track_config.min_hits = t["min_hits"].get<int>();
                    std::cout << "track min_hits: " << config.track_config.min_hits << std::endl;
                }
            }

            if (const auto tailgating_config = j.find("tailgating"); tailgating_config != j.end())
            {
                if (!tailgating_config->is_object())
                {
                    throw std::invalid_argument("tailgating must be an object");
                }
                const auto method_field = tailgating_config->find("method");
                if (method_field == tailgating_config->end() || !method_field->is_string())
                {
                    throw std::invalid_argument("tailgating.method must be a string");
                }
                const auto &method = method_field->get_ref<const std::string &>();
                if (method != tailgating::RoiOccupancy::method_name && method != tailgating::PassageTiming::method_name)
                {
                    throw std::invalid_argument("tailgating.method must be roi_occupancy or passage_timing");
                }
                const auto settings = tailgating_config->find(method);
                if (settings == tailgating_config->end() || !settings->is_object())
                {
                    throw std::invalid_argument("tailgating." + method + " must be a configuration object");
                }

                if (method == tailgating::PassageTiming::method_name)
                {
                    config.passage_timing = tailgating::read_passage_timing_config(*settings);
                }
                else
                {
                    if (!settings->contains("roi"))
                    {
                        throw std::invalid_argument("tailgating.roi_occupancy.roi is required");
                    }
                    const auto &roi = settings->at("roi");
                    if (!roi.is_array() || roi.size() < 3)
                    {
                        throw std::invalid_argument("tailgating.roi_occupancy.roi must have at least three vertices");
                    }
                    std::vector<cv::Point2f> vertices;
                    vertices.reserve(roi.size());
                    for (const auto &vertex : roi)
                    {
                        if (!vertex.is_array() || vertex.size() != 2 ||
                            !vertex[0].is_number() || !vertex[1].is_number())
                        {
                            throw std::invalid_argument("Each tailgating.roi_occupancy.roi vertex must be an [x, y] pair");
                        }
                        const auto x = vertex[0].get<double>();
                        const auto y = vertex[1].get<double>();
                        if (x < 0.0 || x > 1.0 || y < 0.0 || y > 1.0)
                        {
                            throw std::invalid_argument("tailgating.roi_occupancy.roi coordinates must be in [0, 1]");
                        }
                        vertices.emplace_back(static_cast<float>(x), static_cast<float>(y));
                    }
                    if (cv::contourArea(vertices) == 0.0)
                    {
                        throw std::invalid_argument("tailgating.roi_occupancy.roi must enclose a nonzero area");
                    }
                    config.roi_occupancy = tailgating::RoiOccupancyConfig{
                        std::move(vertices), tailgating::read_box_anchor(*settings, tailgating::RoiOccupancy::method_name)};
                }
            }

            std::cout << "read config from: " << config_path << " success" << std::endl;

            return config;
        }
        catch (const std::exception &e)
        {
            std::cout << "read config from: " << config_path << " fail" << std::endl;
            std::cerr << e.what() << '\n';
            return config;
        }
    }

}

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "global_funcs.hpp"
#include "tailgating/region_config_json.hpp"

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

            if (j.contains("filter_person_on_bicycle"))
            {
                auto t = j["filter_person_on_bicycle"];
                if (t.contains("enable"))
                {
                    config.filter_person_on_bicycle_config.enable = t["enable"].get<bool>();
                    std::cout << "filter_person_on_bicycle enable: " << config.filter_person_on_bicycle_config.enable << std::endl;
                }
                if (t.contains("target_id"))
                {
                    config.filter_person_on_bicycle_config.target_id = t["target_id"].get<int>();
                    std::cout << "filter_person_on_bicycle target_id: " << config.filter_person_on_bicycle_config.target_id << std::endl;
                }
                if (t.contains("ref_id"))
                {
                    config.filter_person_on_bicycle_config.ref_id = t["ref_id"].get<int>();
                    std::cout << "filter_person_on_bicycle ref_id: " << config.filter_person_on_bicycle_config.ref_id << std::endl;
                }
                if (t.contains("threshold"))
                {
                    config.filter_person_on_bicycle_config.threshold = t["threshold"].get<float>();
                    std::cout << "filter_person_on_bicycle threshold: " << config.filter_person_on_bicycle_config.threshold << std::endl;
                }
                if (t.contains("use_ioa"))
                {
                    config.filter_person_on_bicycle_config.use_ioa = t["use_ioa"].get<bool>();
                    std::cout << "filter_person_on_bicycle use_ioa: " << config.filter_person_on_bicycle_config.use_ioa << std::endl;
                }
            }

            if (const auto tailgating_config = j.find("tailgating"); tailgating_config != j.end())
            {
                config.tailgating_regions = tailgating::read_region_configs(*tailgating_config);
            }

            std::cout << "read config from: " << config_path << " success" << std::endl;

            return config;
        }
        catch (const std::exception &e)
        {
            std::cout << "read config from: " << config_path << " fail" << std::endl;
            std::cerr << e.what() << '\n';
            throw;
        }
    }

    // 判断文件名是否是图片格式 (使用 filesystem)
    bool is_image_file(const std::filesystem::path &filepath)
    {
        std::string ext = filepath.extension().string();
        // 将后缀统一转换为小写进行比较
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        return ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".bmp";
    }
}

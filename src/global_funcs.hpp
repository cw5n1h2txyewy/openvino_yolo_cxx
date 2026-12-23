#ifndef GLOBAL_FUNCS_HPP
#define GLOBAL_FUNCS_HPP
#pragma once

#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <filesystem>
#include <opencv2/opencv.hpp>
#include <nlohmann/json.hpp>
#include "global_vars.hpp"

#if defined(YOLO_DEMO_RKNN)
#include "yolo/image_buffer.hpp"
#endif

namespace Global
{

    GereralConfig read_config(const std::string &config_path);
    bool is_image_file(const std::filesystem::path &filepath);

}

#endif // GLOBAL_FUNCS_HPP

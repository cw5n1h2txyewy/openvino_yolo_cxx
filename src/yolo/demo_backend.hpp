#pragma once

#include "yolo/openvino_yolo11_det_inference.hpp"

namespace demo
{
    using Inference = yolo::OpenvinoYolo11DetInference;

    inline Inference make_inference(const Global::DetectConfig &config)
    {
        return Inference(config.model_path, config.model_input_shape, config.classes);
    }

    inline std::vector<Global::YoloDetectBox> infer(
        Inference &inference, cv::Mat &image, const Global::DetectConfig &config)
    {
        return inference.infer(image, config.conf_threshold, config.nms_threshold);
    }

    inline cv::VideoCapture open_video(const std::string &video_path)
    {
        return cv::VideoCapture(video_path);
    }

    inline cv::VideoWriter open_video_writer(const std::string &output_path, double fps, cv::Size size)
    {
        return cv::VideoWriter(output_path, cv::VideoWriter::fourcc('m', 'p', '4', 'v'), fps, size);
    }
}

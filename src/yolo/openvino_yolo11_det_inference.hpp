#ifndef OPENVINO_YOLO11_DET_INFERENCE_HPP
#define OPENVINO_YOLO11_DET_INFERENCE_HPP
#pragma once

#include <string>
#include <vector>
#include <map>
#include <array>
#include <random>
#include <filesystem>
#include <utility>
#include <opencv2/opencv.hpp>
#include <openvino/openvino.hpp>
#include "global_vars.hpp"

namespace fs = std::filesystem;

namespace yolo
{

    class OpenvinoYolo11DetInference
    {
    private:
        ov::Core _core;
        ov::CompiledModel _compiled_model;   // OpenVINO compiled model
        ov::InferRequest _inference_request; // OpenVINO inference request

        cv::Size _model_input_shape;  // Input shape of the model (width, height)
        cv::Size _model_output_shape; // Output shape of the model (width, height)

    public:
        std::map<int, std::string> _classes = Global::default_classes;
        void init_model(
            const std::string &model_path,
            const cv::Size &model_input_shape = cv::Size(640, 640))
        {
            std::cout << "\n---------- start init_model ----------" << std::endl;

            std::shared_ptr<ov::Model> model = _core.read_model(model_path);

            // If the model has dynamic shapes, reshape it to the specified input shape
            if (model->is_dynamic())
                model->reshape({1, 3, static_cast<long int>(model_input_shape.height), static_cast<long int>(model_input_shape.width)});

            int width, height;

            // pre_process setup for the model
            ov::preprocess::PrePostProcessor ppp = ov::preprocess::PrePostProcessor(model);
            ppp.input()
                .tensor()
                .set_element_type(ov::element::u8)
                .set_layout("NHWC")
                .set_color_format(ov::preprocess::ColorFormat::BGR);
            ppp.input()
                .preprocess()
                .convert_color(ov::preprocess::ColorFormat::RGB)
                // .convert_layout("NCHW")
                .convert_element_type(ov::element::f32)
                .scale({255, 255, 255});
            ppp.input()
                .model()
                .set_layout("NCHW");
            // 1. 告诉 OpenVINO，模型原始的输出布局是 [1, 84, 8400]，即 NCH
            ppp.output()
                .model()
                .set_layout("NCH");
            // 2. 告诉 OpenVINO，我期望最终拿到的 C++ 内存布局是 [1, 8400, 84]，即 NHC
            ppp.output()
                .tensor()
                .set_layout("NHC")
                .set_element_type(ov::element::f32);

            model = ppp.build(); // Build the preprocessed model

            // Get input shape from the model
            const std::vector<ov::Output<ov::Node>> inputs = model->inputs();
            const ov::Shape input_shape = inputs[0].get_shape();
            std::cout << "ov input_shape: " << input_shape << std::endl;
            height = input_shape[1];
            width = input_shape[2];
            const cv::Size new_input_shape(width, height);
            std::cout << "cv _model_input_shape shape(wxh): " << new_input_shape << std::endl;

            // Get output shape from the model
            const std::vector<ov::Output<ov::Node>> outputs = model->outputs();
            const ov::Shape output_shape = outputs[0].get_shape();
            std::cout << "ov output_shape: " << output_shape << std::endl;
            height = output_shape[1];
            width = output_shape[2];
            const cv::Size new_output_shape(width, height);
            std::cout << "cv _model_output_shape shape(wxh): " << new_output_shape << std::endl;

            // Compile the model for inference
            auto compiled_model = _core.compile_model(model, "AUTO");
            auto inference_request = compiled_model.create_infer_request();

            // 新模型准备成功后再替换现有资源，避免重载失败留下不一致状态。
            _inference_request = std::move(inference_request);
            _compiled_model = std::move(compiled_model);
            _model_input_shape = new_input_shape;
            _model_output_shape = new_output_shape;

            std::cout << "---------- init_model end ----------\n"
                      << std::endl;
        }

        // Constructor to initialize the model with specified input shape
        OpenvinoYolo11DetInference(
            const std::string &model_path,
            const cv::Size model_input_shape,
            const std::map<int, std::string> &classes = Global::default_classes)
        {
            if (!fs::exists(model_path))
            {
                throw std::invalid_argument("Model file" + model_path + " does not exist");
            }

            this->_classes = classes;
            init_model(model_path, model_input_shape);
        }

        std::vector<Global::YoloDetectBox> infer(
            cv::Mat &image,
            const float conf_threshold = 0.25,
            const float nms_threshold = 0.5)
        {
            // std::cout << "\n---------- start infer ----------" << std::endl;

            float scale_factor = pre_process(image); // Preprocess the input image
            this->_inference_request.infer();        // Run inference
            auto detect_results = post_process(
                conf_threshold,
                nms_threshold,
                scale_factor,
                image.size()); // Postprocess the inference results

            // std::cout << "---------- infer end ----------\n"
            //           << std::endl;
            return detect_results;
        }

        // Method to preprocess the input image
        float pre_process(const cv::Mat &image)
        {
            // std::cout << "\n---------- start pre_process ----------" << std::endl;

            float scale_factor = std::min(
                static_cast<float>(this->_model_input_shape.width) / static_cast<float>(image.cols),
                static_cast<float>(this->_model_input_shape.height) / static_cast<float>(image.rows));
            int new_width = static_cast<int>(image.cols * scale_factor);
            int new_height = static_cast<int>(image.rows * scale_factor);

            cv::Mat resized_image;
            // 缩放高宽的长边为最大长度
            cv::resize(image, resized_image, {new_width, new_height}, 0, 0, cv::INTER_AREA); // Resize the image to imagech the model input shape

            // std::cout << "resized_image size(wxh): " << resized_image.size() << std::endl;
            // cv::imshow("resized_image", resized_image);
            // cv::waitKey(0);

            // 填充bottom和right的长度
            int delta_w = this->_model_input_shape.width - new_width;
            int delta_h = this->_model_input_shape.height - new_height;
            cv::copyMakeBorder(
                resized_image,
                resized_image,
                0,
                delta_h,
                0,
                delta_w,
                cv::BORDER_CONSTANT,
                cv::Scalar(0, 0, 0));

            // std::cout << "copyMakeBorder image size(wxh): " << resized_image.size() << std::endl;
            // cv::imshow("resized_image", resized_image);
            // cv::waitKey(0);

            ov::Tensor input_tensor = this->_inference_request.get_input_tensor();
            uint8_t *input_data = input_tensor.data<uint8_t>();
            size_t bytes_to_copy = resized_image.total() * resized_image.elemSize();
            memcpy(input_data, resized_image.data, bytes_to_copy);

            this->_inference_request.set_input_tensor(input_tensor); // Set input tensor for inference

            // std::cout << "---------- pre_process end ----------\n"
            //           << std::endl;
            return scale_factor;
        }

        // Method to postprocess the inference results
        std::vector<Global::YoloDetectBox> post_process(
            const float conf_threshold,
            const float nms_threshold,
            const float scale_factor,
            const cv::Size &original_shape)
        {
            // std::cout << "\n---------- start post_process ----------" << std::endl;

            std::vector<int> class_list;
            std::vector<float> confidence_list;
            std::vector<cv::Rect> box_list;
            std::vector<cv::Rect> nms_box_list; // 专门用于 NMS 的带偏移量框列表

            // 1. (原始模型)获取原始的 84 x 8400 矩阵
            // 8400 列：代表模型预测出的 8400 个候选框（Anchors）。
            // 84 行：代表每个候选框的 84 个属性。前 4 个是中心点坐标和宽高 (cx,cy,w,h)，后 80 个是该框属于 80 个类别的得分。
            // 修改:
            //      (1). 可以通过下方的转置将其转为 8400 x 84 矩阵。
            //      (2). 通过模型初始化 ppp 来直接修改输出格式
            const float *detections = this->_inference_request.get_output_tensor().data<const float>();
            // Create OpenCV imagerix from output tensor
            // clone 是因为 cv::Mat 使用指针创建 Mat 时没有拷贝数据, 所以这里需要 clone 一份数据
            const cv::Mat detection_outputs = cv::Mat(this->_model_output_shape, CV_32F, const_cast<float *>(detections)).clone();
            // std::cout << "detection_outputs shape(wxh): " << detection_outputs.size() << std::endl;

            // 设定一个足够大的常量作为偏移基数 (通常 YOLO 输入是 640 或 1280，4096 绝对够用)
            const int max_wh = 4096;

            // 2. 将其转置为 8400 x 84 (行数变成 8400，列数变成 84)
            // cv::Mat detection_outputs = detection_outputs.t();
            // std::cout << "detection_outputs shape(wxh): " << detection_outputs.size() << std::endl;

            // Iterate over detections and collect class IDs, confidence scores, and bounding boxes
            // 循环 8400 次，每次处理一列（即一个预测框）
            for (int i = 0; i < detection_outputs.rows; ++i)
            {
                // detection_outputs.row(i)：取第 i 个预测框的所有数据（84个值）。
                // .colRange(4, detection_outputs.cols)：跳过前 4 个位置坐标参数，截取第 4 到第 83 行。这 80 个值就是该框在 80 个分类上的概率得分。
                const cv::Mat _classesscores = detection_outputs.row(i).colRange(4, detection_outputs.cols);

                // 找出得分最高的值赋给 score，并把该得分的**索引（类别 ID）**赋给 class_id.x
                cv::Point class_id;
                double score;
                cv::minMaxLoc(_classesscores, nullptr, &score, nullptr, &class_id); // Find the class with the highest score

                // Check if the detection meets the confidence threshold
                if (score > conf_threshold)
                {
                    class_list.push_back(class_id.x);
                    confidence_list.push_back(score);

                    const float cx = detection_outputs.at<float>(i, 0);
                    const float cy = detection_outputs.at<float>(i, 1);
                    const float w = detection_outputs.at<float>(i, 2);
                    const float h = detection_outputs.at<float>(i, 3);

                    // 1. 保存原始真实的预测框（用于最终结果提取和绘制）
                    cv::Rect box;
                    box.x = static_cast<int>((cx - w / 2));
                    box.y = static_cast<int>((cy - h / 2));
                    box.width = static_cast<int>(w);
                    box.height = static_cast<int>(h);
                    box_list.push_back(box);

                    // 2. 生成带偏移量的框（仅用于送入 NMS 函数）
                    cv::Rect nms_box;
                    nms_box.x = box.x + class_id.x * max_wh;
                    nms_box.y = box.y + class_id.x * max_wh;
                    nms_box.width = box.width;
                    nms_box.height = box.height;
                    nms_box_list.push_back(nms_box);
                }
            }

            // Apply Non-Maximum Suppression (NMS) to filter overlapping bounding boxes
            std::vector<int> NMS_result;
            // 【核心修改】这里传入的是带偏移量的 nms_box_list，而不是原来的 box_list
            cv::dnn::NMSBoxes(nms_box_list, confidence_list, conf_threshold, nms_threshold, NMS_result);

            std::vector<Global::YoloDetectBox> boxes;
            // Collect final detections after NMS
            for (int i = 0; i < NMS_result.size(); ++i)
            {
                Global::YoloDetectBox box;
                int id = NMS_result[i];

                box.class_id = class_list[id];
                box.class_name = this->_classes[box.class_id];
                box.confidence = confidence_list[id];

                // 这里依然使用未加偏移量的真实 box_list[id] 来还原坐标
                auto _box = get_bounding_box(box_list[id], scale_factor, original_shape);
                box.left = _box[0];
                box.top = _box[1];
                box.right = _box[2];
                box.bottom = _box[3];

                boxes.push_back(box);
            }

            // std::cout << "---------- post_process end ----------\n"
            //           << std::endl;
            return boxes;
        }

        // Method to get the bounding box in the correct scale
        std::array<int, 4> get_bounding_box(const cv::Rect &src, const float scale_factor, const cv::Size &original_shape)
        {
            // 1. 将基于 640x640 尺度的坐标和宽高，按比例还原回原图尺度
            int left = static_cast<int>(src.x / scale_factor);
            int top = static_cast<int>(src.y / scale_factor);
            int width = static_cast<int>(src.width / scale_factor);
            int height = static_cast<int>(src.height / scale_factor);

            // 2. 构建还原后的预测框
            cv::Rect scaled_box(left, top, width, height);

            // 3. 构建代表原始图像物理边界的框
            cv::Rect image_rect(0, 0, original_shape.width, original_shape.height);

            // 4. 【核心安全机制】求交集，自动切除越界部分
            cv::Rect safe_box = scaled_box & image_rect;

            // 5. 提取安全截断后的左上角和右下角坐标
            int safe_left = safe_box.x;
            int safe_top = safe_box.y;
            int safe_right = safe_box.x + safe_box.width;
            int safe_bottom = safe_box.y + safe_box.height;

            return {safe_left, safe_top, safe_right, safe_bottom};
        }
    };

} // namespace yolo

#endif // OPENVINO_YOLO11_DET_INFERENCE_HPP

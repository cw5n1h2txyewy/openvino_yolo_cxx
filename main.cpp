#include <algorithm>
#include <iostream>
#include <set>
#include <string>
#include <string_view>
#include <stdexcept>
#include <filesystem>
#include <opencv2/opencv.hpp>
#include "yolo/openvino_yolo11_det_inference.hpp"
#include "ByteTrack/BYTETracker.h"
#include "utils/functions.hpp"
#include "utils/point_polygon_test.hpp"
#include "utils/cv_math.hpp"
#include "global_vars.hpp"
#include "global_funcs.hpp"

namespace fs = std::filesystem;

struct DetectResult
{
    std::deque<Global::YoloDetectBox> detect_box_history;
    // 是否和检测线交叉
    bool is_crossed = false;
};

namespace
{
    constexpr std::size_t tailgating_min_people = 2;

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

    bool person_in_gate(const Global::YoloDetectBox &box, const std::vector<cv::Point> &polygon)
    {
        return box.class_name == "person" && detect_utils::box_polygon_test(box, polygon) >= 0;
    }

    void draw_gate_occupancy(
        cv::Mat &image,
        const std::vector<cv::Point> &polygon,
        std::size_t people,
        const std::string &track_ids = {})
    {
        const bool alarm = people >= tailgating_min_people;
        const cv::Scalar color = alarm ? cv::Scalar(0, 0, 255) : cv::Scalar(0, 255, 0);
        detect_utils::draw_closed_polygon(image, polygon, color, 3);
        std::string label = std::string(alarm ? "TAILGATING - " : "") + "People in gate: " + std::to_string(people);
        if (!track_ids.empty())
        {
            label += " | Track IDs: [" + track_ids + "]";
        }
        constexpr double default_font_scale = 0.8;
        constexpr int label_padding = 10;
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

    std::size_t draw_detected_gate_occupancy(
        cv::Mat &image,
        const std::vector<Global::YoloDetectBox> &boxes,
        const std::vector<cv::Point2f> &normalized_roi)
    {
        const auto polygon = gate_polygon(image.size(), normalized_roi);
        const auto people = static_cast<std::size_t>(std::count_if(boxes.begin(), boxes.end(), [&](const auto &box) {
            return person_in_gate(box, polygon);
        }));
        draw_gate_occupancy(image, polygon, people);
        return people;
    }

    void show_tracked_gate_occupancy(
        cv::Mat &frame,
        const std::vector<Global::YoloDetectBox> &track_boxes,
        const std::vector<cv::Point2f> &normalized_roi,
        int frame_number,
        std::set<std::vector<std::uint64_t>> &reported_groups)
    {
        const auto polygon = gate_polygon(frame.size(), normalized_roi);
        std::vector<std::uint64_t> ids;
        for (const auto &box : track_boxes)
        {
            if (box.track_id != 0 && person_in_gate(box, polygon))
            {
                ids.push_back(box.track_id);
            }
        }
        // The group stays the same when the tracker returns the boxes in a different order.
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());

        std::string track_ids;
        for (const auto id : ids)
        {
            if (!track_ids.empty())
            {
                track_ids += ", ";
            }
            track_ids += std::to_string(id);
        }
        draw_gate_occupancy(frame, polygon, ids.size(), track_ids);
        if (ids.size() >= tailgating_min_people && reported_groups.insert(ids).second)
        {
            std::cout << "Frame " << frame_number << ", people in gate: " << ids.size()
                      << ", tailgating: ALARM, track IDs: [" << track_ids << "]\n";
        }
    }
}

int predict_image(
    const Global::GereralConfig &config,
    const std::string &image_path,
    bool filter_boxes_by_polygon,
    bool show_windows)
{
    const bool tailgating = !config.tailgating_roi.empty();
    std::string output_path = fs::path(image_path).stem().string() + (tailgating ? "--tailgating.jpg" : "--predict.jpg");
    std::cout << "save predict image to " << output_path << std::endl;

    cv::Mat image = cv::imread(image_path);
    if (image.empty())
    {
        std::cout << "image_path: " << image_path << "read failed" << std::endl;
        return -1;
    }
    std::cout << "image size: " << image.size() << std::endl;
    // cv::imshow("image", image);
    // cv::waitKey(0);

    // Initialize the YOLO inference with the specified model and parameters
    yolo::OpenvinoYolo11DetInference inference = {
        config.detect_config.model_path,
        config.detect_config.model_input_shape,
        config.detect_config.classes};

    // Run inference on the input image
    auto detect_boxes = inference.infer(image, config.detect_config.conf_threshold, config.detect_config.nms_threshold);
    std::cout << "detect_boxes num = " << detect_boxes.size() << std::endl;
    std::cout << "detect_boxes:" << std::endl;
    for (const auto &detect_box : detect_boxes)
    {
        std::cout << "    class_id: " << detect_box.class_id
                  << ", class_name: " << detect_box.class_name
                  << ", confidence: " << detect_box.confidence
                  << ", box : [" << detect_box.left
                  << ", " << detect_box.top
                  << ", " << detect_box.right
                  << ", " << detect_box.bottom << "]" << std::endl;
    }

    cv::Mat draw_image = image.clone();

    // 过滤出在多边形内部的目标
    if (filter_boxes_by_polygon)
    {
        // 创建一个多边形,每个点都是 (x, y), 左上角是原点
        std::vector<cv::Point> polygon = {
            cv::Point(0, 200),
            cv::Point(600, 700),
            cv::Point(50, 1000),
            cv::Point(250, 800),
            cv::Point(100, 700)};
        auto inside_boxes = detect_utils::filter_boxes_by_polygon(detect_boxes, polygon);
        std::cout << "inside_boxes num = " << inside_boxes.size() << std::endl;

        // 绘制多边形
        detect_utils::draw_closed_polygon(draw_image, polygon);
        detect_boxes = std::move(inside_boxes);
    }

    detect_utils::draw_detected_object(draw_image, detect_boxes);
    if (tailgating)
    {
        const auto people = draw_detected_gate_occupancy(draw_image, detect_boxes, config.tailgating_roi);
        std::cout << "People in gate: " << people
                  << ", tailgating: " << (people >= tailgating_min_people ? "ALARM" : "clear") << '\n';
    }

    if (!cv::imwrite(output_path, draw_image))
    {
        std::cerr << "Error: Could not write image: " << output_path << '\n';
        return -1;
    }
    std::cout << "Image processing complete. Output saved to: " << output_path << std::endl;

    if (show_windows)
    {
        cv::imshow("draw_image", draw_image);
        cv::waitKey(0);
    }

    return 0;
}

int predict_video(const Global::GereralConfig &config, const std::string &video_path, bool show_windows)
{
    const bool tailgating = !config.tailgating_roi.empty();
    std::string output_path = fs::path(video_path).stem().string() + (tailgating ? "--tailgating.mp4" : "--predict.mp4");
    std::cout << "save predict video to " << output_path << std::endl;

    // 1. 初始化 YOLO 推理
    yolo::OpenvinoYolo11DetInference inference = {
        config.detect_config.model_path,
        config.detect_config.model_input_shape,
        config.detect_config.classes};

    // 2. 打开输入视频
    cv::VideoCapture cap(video_path);
    if (!cap.isOpened())
    {
        std::cout << "Error: Could not open video file: " << video_path << std::endl;
        return -1;
    }

    // 获取视频的基本属性，用于初始化 VideoWriter
    int frame_width = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_WIDTH));
    int frame_height = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_HEIGHT));
    double fps = cap.get(cv::CAP_PROP_FPS);

    // 3. 初始化 VideoWriter (写入视频文件)
    // 这里使用 mp4v 编码器生成 .mp4 格式的视频
    cv::VideoWriter writer(output_path, cv::VideoWriter::fourcc('m', 'p', '4', 'v'), fps, cv::Size(frame_width, frame_height));
    if (!writer.isOpened())
    {
        std::cout << "Error: Could not open VideoWriter for: " << output_path << std::endl;
        return -1;
    }

    cv::Mat frame;
    int frame_count = 0;
    bool previous_alarm = false;
    std::cout << "Start processing video..." << std::endl;

    // 4. 循环读取视频帧
    while (cap.read(frame))
    {
        if (frame.empty())
        {
            break; // 视频结束
        }

        // 进行目标检测
        auto detect_boxes = inference.infer(frame, config.detect_config.conf_threshold, config.detect_config.nms_threshold);
        std::cout << "detect_boxes size: " << detect_boxes.size() << std::endl;

        // 记录帧ID
        for (auto &box : detect_boxes)
        {
            box.frame_id = frame_count;
        }

        // 将检测框绘制到当前帧上
        detect_utils::draw_detected_object(frame, detect_boxes);
        if (tailgating)
        {
            const auto people = draw_detected_gate_occupancy(frame, detect_boxes, config.tailgating_roi);
            const bool alarm = people >= tailgating_min_people;
            if (alarm != previous_alarm)
            {
                std::cout << "Frame " << (frame_count + 1) << ", people in gate: " << people
                          << ", tailgating: " << (alarm ? "ALARM" : "clear") << '\n';
                previous_alarm = alarm;
            }
        }

        // 将处理后的帧写入输出视频文件
        writer.write(frame);

        if (show_windows)
        {
            cv::imshow("Video Inference", frame);
            if (cv::waitKey(1) == 27)
            {
                std::cout << "Video processing interrupted by user." << std::endl;
                break;
            }
        }

        frame_count++;
        if (frame_count % 30 == 0)
        {
            std::cout << "Processed " << frame_count << " frames..." << std::endl;
        }
    }

    // 5. 释放资源
    cap.release();
    writer.release();
    if (show_windows)
    {
        cv::destroyAllWindows();
    }

    std::cout << "Video processing complete. Output saved to: " << output_path << std::endl;
    return 0;
}

int track_video(
    const Global::GereralConfig &config,
    const std::string &video_path,
    bool enable_multi_class_tracking,
    bool enable_line_detection,
    bool show_windows)
{
    const bool tailgating = !config.tailgating_roi.empty();
    std::string output_path = fs::path(video_path).stem().string() + "--track" +
                              (enable_multi_class_tracking ? "--in_multi_class" : "--in_single_class") +
                              (tailgating ? "--tailgating.mp4" : ".mp4");
    std::cout << "save track video to " << output_path << std::endl;

    // 追踪id 和追踪结果
    std::map<std::uint64_t, DetectResult> track_id2track_context;
    std::set<std::vector<std::uint64_t>> reported_groups;
    size_t detect_box_max_history_len = 30;

    // 1. 初始化 YOLO 推理
    yolo::OpenvinoYolo11DetInference inference = {
        config.detect_config.model_path,
        config.detect_config.model_input_shape,
        config.detect_config.classes};

    // BYTETracker 参数解释
    // max_time_lost 死亡倒计时，目标丢失（未匹配到检测框）后，在内存中保留等待重新出现的总帧数
    // track_high_thresh 高分界线，得分大于此值的框为“高分框”，参与第一轮常规匹配。
    // track_low_thresh 低分界线，得分在此值与高分界线之间的为“低分框”，参与第二轮遮挡修补；低于此值的框直接丢弃。
    // new_track_thresh 出生门槛，只有得分大于此值的检测框，才能被初始化为全新的追踪目标。
    // high_match_thresh/low_match_thresh/unconfirmed_match_thresh 认亲标准，判定检测框与已有轨迹“是否为同一目标”的匹配代价容忍度（通常基于 IoU）。越高，越容易匹配；越低，越难匹配。
    //  什么时候应该调高（比如 0.8 ~ 0.9）？
    //      视频帧率（FPS）较低时。
    //      目标运动速度极快时。
    //      原因： 这种情况下，目标在相邻两帧之间的位移跨度很大，导致上一帧的预测框和这一帧的检测框交集 (IoU) 很小。如果不把容忍度调高，追踪器会认为老目标消失了，新目标出现了，导致疯狂闪烁和切换 ID。
    //  什么时候应该调低（比如 0.4 ~ 0.5）？
    //      画面极其拥挤密集时（例如密集的车流、十字路口的人群）。
    //      原因： 当多个目标靠得非常近时，如果追踪器太宽容，很容易发生 ID 劫持（比如 A 车和 B 车并排，追踪器把 A 的 ID 错误地连到了 B 的检测框上）。降低阈值能逼迫追踪器变得“严谨”，只认准那个跟历史轨迹重合度最高的目标。
    // high_match_thresh 已追踪到的轨迹+丢失的规矩 vs 高分目标 的阈值
    // low_match_thresh 剩余已追踪到的轨迹 vs 低分目标 的阈值
    // unconfirmed_match_thresh 候选轨迹 vs 剩余高分目标 的阈值
    // min_hits 连续追踪到多少帧才认定是追踪目标

    // 2. 初始化追踪器
    std::map<int, ByteTrack::BYTETracker> trackers;
    if (!enable_multi_class_tracking)
    {
        // 单个追踪器
        trackers[0] = ByteTrack::BYTETracker{
            config.track_config.max_time_lost,
            config.track_config.track_high_thresh,
            config.track_config.track_low_thresh,
            config.track_config.new_track_thresh,
            config.track_config.high_match_thresh,
            config.track_config.low_match_thresh,
            config.track_config.unconfirmed_match_thresh,
            config.track_config.min_hits};
    }
    else
    {
        // 每个类别1个追踪器
        for (const auto &[id, name] : config.detect_config.classes)
        {
            trackers[id] = ByteTrack::BYTETracker{
                config.track_config.max_time_lost,
                config.track_config.track_high_thresh,
                config.track_config.track_low_thresh,
                config.track_config.new_track_thresh,
                config.track_config.high_match_thresh,
                config.track_config.low_match_thresh,
                config.track_config.unconfirmed_match_thresh,
                config.track_config.min_hits};
        }
    }
    std::cout << "trackers size: " << trackers.size() << std::endl;

    // 3. 判断线
    // 需要根据视频自定义
    std::vector<cv::Point> detect_points = {cv::Point(500, 500), cv::Point(1420, 500)};
    auto in_direction = Global::Direction::DOWN;
    int in_number = 0;
    int out_number = 0;

    // 4. 打开输入视频
    cv::VideoCapture cap(video_path);
    if (!cap.isOpened())
    {
        std::cout << "Error: Could not open video file: " << video_path << std::endl;
        return -1;
    }

    // 获取视频的基本属性，用于初始化 VideoWriter
    int frame_width = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_WIDTH));
    int frame_height = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_HEIGHT));
    double fps = cap.get(cv::CAP_PROP_FPS);

    // 4. 初始化 VideoWriter (写入视频文件)
    // 这里使用 mp4v 编码器生成 .mp4 格式的视频
    cv::VideoWriter writer(output_path, cv::VideoWriter::fourcc('m', 'p', '4', 'v'), fps, cv::Size(frame_width, frame_height));
    if (!writer.isOpened())
    {
        std::cout << "Error: Could not open VideoWriter for: " << output_path << std::endl;
        return -1;
    }

    cv::Mat frame;
    int frame_count = 0;
    std::cout << "Start processing video..." << std::endl;

    // 5. 循环读取视频帧
    while (cap.read(frame))
    {
        if (frame.empty())
        {
            break; // 视频结束
        }

        // 进行目标检测
        auto detect_boxes = inference.infer(frame, config.detect_config.conf_threshold, config.detect_config.nms_threshold);
        std::cout << "detect_boxes size: " << detect_boxes.size() << std::endl;

        // 记录帧ID
        for (auto &box : detect_boxes)
        {
            box.frame_id = frame_count;
        }

        // 追踪
        std::vector<Global::YoloDetectBox> track_boxes;
        track_boxes.reserve(detect_boxes.size());
        if (!enable_multi_class_tracking)
        {
            auto &tracker = trackers[0];
            std::vector<ByteTrack::Object> track_objects = {};
            std::vector<ByteTrack::STrack> tracklets = {};
            std::vector<ByteTrack::STrack> lostTracklets = {};
            std::vector<ByteTrack::STrack> removedTracklets = {};
            int index = 0;
            for (const auto &detect_box : detect_boxes)
            {
                ByteTrack::Object obj;
                obj.target_id = index;
                obj.class_id = detect_box.class_id;
                obj.prob = detect_box.confidence;
                obj.rect = cv::Rect_<float>(
                    static_cast<float>(detect_box.left),
                    static_cast<float>(detect_box.top),
                    static_cast<float>(detect_box.right - detect_box.left),
                    static_cast<float>(detect_box.bottom - detect_box.top));
                track_objects.push_back(obj);
                index += 1;
            }

            // Tracking
            tracker.update(track_objects, tracklets, lostTracklets, removedTracklets);
            std::cout << "tracklets size: " << tracklets.size() << std::endl;
            std::cout << "lostTracklets size: " << lostTracklets.size() << std::endl;
            std::cout << "removedTracklets size: " << removedTracklets.size() << std::endl;

            for (const auto &tracklet : tracklets)
            {
                // 创建新数据
                Global::YoloDetectBox box;
                box.track_id = tracklet.track_id;
                box.class_id = tracklet.class_id;
                box.class_name = inference._classes[box.class_id];
                box.confidence = tracklet.score;
                box.left = tracklet.tlwh[0];
                box.top = tracklet.tlwh[1];
                box.right = tracklet.tlwh[0] + tracklet.tlwh[2];
                box.bottom = tracklet.tlwh[1] + tracklet.tlwh[3];

                // 使用原始检测框, 只是添加 track_id
                // auto box = detect_boxes[tracklet.target_id];
                // box.track_id = tracklet.track_id;

                track_boxes.push_back(box);
            }

            // 删除丢失的 id
            for (const auto &removedTracklet : removedTracklets)
            {
                track_id2track_context.erase(removedTracklet.track_id);
            }

            std::cout << std::endl;
        }
        else
        {
            // 将检测结果按照类别进行分类
            auto class_map = detect_utils::classify_box_id_by_class(detect_boxes);

            for (auto &[class_id, tracker] : trackers)
            {

                std::vector<int> detect_indexes = {};
                if (class_map.find(class_id) != class_map.end())
                {
                    detect_indexes = class_map.at(class_id);
                }

                std::cout << "class_id: " << class_id << " detect_indexes: [";
                for (int index : detect_indexes)
                {
                    std::cout << index << ", ";
                }
                std::cout << "]" << std::endl;

                std::vector<ByteTrack::Object> track_objects = {};
                std::vector<ByteTrack::STrack> tracklets = {};
                std::vector<ByteTrack::STrack> lostTracklets = {};
                std::vector<ByteTrack::STrack> removedTracklets = {};

                // 转换格式
                for (const auto &index : detect_indexes)
                {
                    auto detect_box = detect_boxes[index];

                    ByteTrack::Object obj;
                    obj.target_id = index;
                    obj.class_id = detect_box.class_id;
                    obj.prob = detect_box.confidence;
                    obj.rect = cv::Rect_<float>(
                        static_cast<float>(detect_box.left),
                        static_cast<float>(detect_box.top),
                        static_cast<float>(detect_box.right - detect_box.left),
                        static_cast<float>(detect_box.bottom - detect_box.top));
                    track_objects.push_back(obj);
                }

                // Tracking
                tracker.update(track_objects, tracklets, lostTracklets, removedTracklets);
                std::cout << "class_id: " << class_id << " tracklets size: " << tracklets.size() << std::endl;
                std::cout << "class_id: " << class_id << " lostTracklets size: " << lostTracklets.size() << std::endl;
                std::cout << "class_id: " << class_id << " removedTracklets size: " << removedTracklets.size() << std::endl;

                // 转换格式
                for (const auto &tracklet : tracklets)
                {
                    // 创建新数据
                    Global::YoloDetectBox box;
                    box.track_id = tracklet.track_id;
                    box.class_id = tracklet.class_id;
                    box.class_name = inference._classes[box.class_id];
                    box.confidence = tracklet.score;
                    box.left = tracklet.tlwh[0];
                    box.top = tracklet.tlwh[1];
                    box.right = tracklet.tlwh[0] + tracklet.tlwh[2];
                    box.bottom = tracklet.tlwh[1] + tracklet.tlwh[3];

                    // 使用原始检测框, 只是添加 track_id
                    // auto box = detect_boxes[tracklet.target_id];
                    // box.track_id = tracklet.track_id;

                    track_boxes.push_back(box);
                }

                // 删除丢失的 id
                for (const auto &removedTracklet : removedTracklets)
                {
                    track_id2track_context.erase(removedTracklet.track_id);
                }
            }
            std::cout << std::endl;
        }

        // 记录帧ID
        for (auto &box : track_boxes)
        {
            box.frame_id = frame_count;
            auto &track_context = track_id2track_context[box.track_id];
            auto &detect_box_history = track_context.detect_box_history;
            detect_box_history.push_back(box);
            // 保持队列长度不超过最大配置限制
            while (detect_box_history.size() > detect_box_max_history_len)
            {
                detect_box_history.pop_front();
            }
            std::cout << "track_id: " << box.track_id << " detect_box_history size: " << detect_box_history.size() << std::endl;

            // 绘制检测检测历史
            for (size_t i = 0; i < detect_box_history.size() - 1; i++)
            {
                auto &box1 = detect_box_history[i];
                auto &box2 = detect_box_history[i + 1];
                cv::Point center1 = {(box1.left + box1.right) / 2, (box1.top + box1.bottom) / 2};
                cv::Point center2 = {(box2.left + box2.right) / 2, (box2.top + box2.bottom) / 2};
                cv::line(frame, center1, center2, {0, 255, 0}, 2, cv::LINE_AA);
            }

            if (!enable_line_detection)
                continue; // 不检测是否相交

            if (detect_box_history.size() < 5)
                continue; // 不检测是否相交

            auto &box1 = detect_box_history[0];
            auto &box2 = detect_box_history[detect_box_history.size() - 1];
            cv::Point center1 = {(box1.left + box1.right) / 2, (box1.top + box1.bottom) / 2};
            cv::Point center2 = {(box2.left + box2.right) / 2, (box2.top + box2.bottom) / 2};
            cv::line(frame, center1, center2, {255, 0, 0}, 2, cv::LINE_AA);

            // 判断规矩是否和检测线相交
            auto is_intersect = detect_utils::segments_intersect(center1, center2, detect_points[0], detect_points[1]);
            // 相交且之前未交叉
            if (is_intersect && !track_context.is_crossed)
            {
                track_context.is_crossed = true;
                // 判断角度
                auto angle = detect_utils::calc_segment_angle(center1, center2, detect_utils::CoordSystem::Math);
                if (angle >= 180)
                {
                    if (in_direction == Global::Direction::DOWN)
                    {
                        in_number++;
                    }
                    else
                    {
                        out_number++;
                    }
                }
                else
                {
                    if (in_direction == Global::Direction::DOWN)
                    {
                        out_number++;
                    }
                    else
                    {
                        in_number++;
                    }
                }
            }
            // 不相交且之前已交叉
            else if (!is_intersect && track_context.is_crossed)
            {
                track_context.is_crossed = false;
            }
        }

        // 将检测框绘制到当前帧上
        detect_utils::draw_detected_object(frame, track_boxes);

        if (tailgating)
        {
            show_tracked_gate_occupancy(frame, track_boxes, config.tailgating_roi, frame_count + 1, reported_groups);
        }

        if (enable_line_detection)
        {
            // 绘制检测线
            cv::line(frame, detect_points[0], detect_points[1], {0, 0, 255}, 2, cv::LINE_AA);

            cv::putText(frame, "in_number: " + std::to_string(in_number), cv::Point(10, 30), cv::FONT_HERSHEY_SIMPLEX, 1, {0, 69, 255}, 2);
            cv::putText(frame, "out_number: " + std::to_string(out_number), cv::Point(10, 60), cv::FONT_HERSHEY_SIMPLEX, 1, {0, 69, 255}, 2);
        }

        // 将处理后的帧写入输出视频文件
        writer.write(frame);

        if (show_windows)
        {
            cv::imshow("Video Inference", frame);
            if (cv::waitKey(1) == 27)
            {
                std::cout << "Video processing interrupted by user." << std::endl;
                break;
            }
        }

        frame_count++;
        if (frame_count % 30 == 0)
        {
            std::cout << "Processed " << frame_count << " frames..." << std::endl;
        }

        std::cout << std::endl;
    }

    // 6. 释放资源
    cap.release();
    writer.release();
    if (show_windows)
    {
        cv::destroyAllWindows();
    }

    std::cout << "Video processing complete. Output saved to: " << output_path << std::endl;
    return 0;
}

namespace
{
    struct CliOptions
    {
        std::string mode;
        std::string model_config_path;
        std::string input_path;
        bool show_help = false;
        bool show_windows = true;
        bool multi_class_tracking = false;
        bool line_detection = false;
        bool tailgating = false;
    };

    void print_usage(std::string_view program)
    {
        std::cout << "Usage: " << program << " --mode <mode> [options]\n"
                  << "Modes: predict_image, predict_video, track_video, filter_boxes, cv_math\n"
                  << "  --model-config <path>  Model configuration JSON, required except for cv_math\n"
                  << "  --input <path>         Image or video, required except for cv_math\n"
                  << "  --multi-class-tracking  Use one tracker per class (track_video only)\n"
                  << "  --line-detection      Enable line-crossing counts (track_video only)\n"
                  << "  --tailgating          Alarm with two or more people in the configured ROI (predict_image, predict_video, track_video)\n"
                  << "  --no-gui              Skip display windows and key waits\n"
                  << "  --help, -h            Show this help\n";
    }

    CliOptions parse_options(int argc, char *argv[])
    {
        CliOptions options;
        for (int i = 1; i < argc; ++i)
        {
            const std::string_view option = argv[i];
            if (option == "--help" || option == "-h")
            {
                options.show_help = true;
                continue;
            }
            if (option == "--no-gui")
            {
                options.show_windows = false;
                continue;
            }
            if (option == "--multi-class-tracking")
            {
                options.multi_class_tracking = true;
                continue;
            }
            if (option == "--line-detection")
            {
                options.line_detection = true;
                continue;
            }
            if (option == "--tailgating")
            {
                options.tailgating = true;
                continue;
            }

            std::string *value;
            if (option == "--mode")
            {
                value = &options.mode;
            }
            else if (option == "--model-config")
            {
                value = &options.model_config_path;
            }
            else if (option == "--input")
            {
                value = &options.input_path;
            }
            else
            {
                throw std::invalid_argument("Unknown argument: " + std::string(option));
            }

            if (!value->empty())
            {
                throw std::invalid_argument("Duplicate option: " + std::string(option));
            }
            if (i + 1 == argc || argv[i + 1][0] == '\0' || std::string_view(argv[i + 1]).starts_with("--"))
            {
                throw std::invalid_argument("Missing value for " + std::string(option));
            }
            *value = argv[++i];
        }
        return options;
    }

    int run_mode(const CliOptions &options)
    {
        const auto &mode = options.mode;
        if (mode.empty())
        {
            throw std::invalid_argument("Missing required option: --mode");
        }
        if (mode != "track_video" && (options.multi_class_tracking || options.line_detection))
        {
            throw std::invalid_argument("--multi-class-tracking and --line-detection require --mode track_video");
        }
        if (options.tailgating && mode != "predict_image" && mode != "predict_video" && mode != "track_video")
        {
            throw std::invalid_argument("--tailgating requires --mode predict_image, predict_video, or track_video");
        }
        if (mode == "cv_math")
        {
            if (!options.model_config_path.empty() || !options.input_path.empty())
            {
                throw std::invalid_argument("cv_math does not use --model-config or --input");
            }
            detect_utils::test_calc_point_distance();
            detect_utils::test_calc_segment_point_distance();
            detect_utils::test_segments_intersect(options.show_windows);
            detect_utils::test_calc_segment_angle(options.show_windows);
            detect_utils::test_calc_rotated_point(options.show_windows);
            detect_utils::test_calc_perpendicular_line(options.show_windows);
            return 0;
        }

        const bool filter_boxes = mode == "filter_boxes";
        const bool image_mode = mode == "predict_image" || filter_boxes;
        if (!image_mode && mode != "predict_video" && mode != "track_video")
        {
            throw std::invalid_argument("Unknown mode: " + mode);
        }
        if (options.model_config_path.empty() || options.input_path.empty())
        {
            throw std::invalid_argument(mode + " requires --model-config and --input");
        }
        if (!fs::is_regular_file(options.model_config_path))
        {
            throw std::invalid_argument("Model configuration file not found: " + options.model_config_path);
        }
        if (!fs::is_regular_file(options.input_path))
        {
            throw std::invalid_argument("Input file not found: " + options.input_path);
        }

        auto config = Global::read_config(options.model_config_path);
        if (config.detect_config.model_path.empty())
        {
            throw std::runtime_error("Missing model_path in configuration: " + options.model_config_path);
        }
        if (options.tailgating && config.tailgating_roi.empty())
        {
            throw std::invalid_argument("--tailgating requires a valid tailgating.roi in " + options.model_config_path);
        }
        if (!options.tailgating)
        {
            config.tailgating_roi.clear();
        }
        if (image_mode)
        {
            if (filter_boxes)
            {
                detect_utils::test_filter_boxes_by_polygon(options.show_windows);
                detect_utils::test_calc_polygons_iou(options.show_windows);
            }
            return predict_image(config, options.input_path, filter_boxes, options.show_windows);
        }
        if (mode == "predict_video")
        {
            return predict_video(config, options.input_path, options.show_windows);
        }
        return track_video(config, options.input_path, options.multi_class_tracking,
                           options.line_detection, options.show_windows);
    }
}

int main(int argc, char *argv[])
{
    try
    {
        const auto options = parse_options(argc, argv);
        if (argc == 1 || options.show_help)
        {
            print_usage(argv[0]);
            return 0;
        }
        return run_mode(options);
    }
    catch (const std::exception &error)
    {
        std::cerr << "Error: " << error.what() << "\nRun with --help for usage.\n";
        return 1;
    }
}

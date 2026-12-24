#include <algorithm>
#include <cctype>
#include <chrono>
#include <iostream>
#include <string>
#include <string_view>
#include <stdexcept>
#include <filesystem>
#include <vector>
#include <opencv2/opencv.hpp>
#include "yolo/demo_backend.hpp"
#include "utils/demo_display.hpp"
#include "ByteTrack/BYTETracker.h"
#include "tailgating/region_detectors.hpp"
#include "utils/functions.hpp"
#include "utils/image_drawing.hpp"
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
    /// 执行一次 YOLO 检测，并输出包含预处理、推理及后处理的耗时（毫秒）。
    std::vector<Global::YoloDetectBox> infer_with_timing(
        demo::Inference &inference,
        cv::Mat &image,
        const Global::DetectConfig &config)
    {
        const auto start = std::chrono::steady_clock::now();
        auto boxes = demo::infer(inference, image, config);
        const auto elapsed_ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - start).count();
        std::cout << "YOLO detection time: " << elapsed_ms << " ms" << std::endl;
        return boxes;
    }
}

int predict_image(
    const Global::GereralConfig &config,
    const std::string &image_path,
    const std::string &output_stem,
    bool filter_boxes_by_polygon,
    bool show_windows)
{
    // 检测尾随
    tailgating::RegionDetectors tailgating_regions(config.tailgating_regions, &std::cout);

    const auto suffix = tailgating_regions.output_suffix();
    std::string output_path = output_stem +
                              std::string(suffix.empty() ? "--predict" : suffix) + ".jpg";
    std::cout << "save predict image to " << output_path << std::endl;

    cv::Mat image = cv::imread(image_path);
    if (image.empty())
    {
        std::cout << "image_path: " << image_path << "read failed" << std::endl;
        return -1;
    }
    std::cout << "image size: " << image.size() << std::endl;

    // Initialize the YOLO inference with the specified model and parameters
    auto inference = demo::make_inference(config.detect_config);

    // Run inference on the input image
    auto detect_boxes = infer_with_timing(inference, image, config.detect_config);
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

    // 检测尾随
    const auto regions = tailgating_regions.detect(draw_image.size(), detect_boxes);
    tailgating_regions.draw(draw_image, regions);

    if (!cv::imwrite(output_path, draw_image))
    {
        std::cerr << "Error: Could not write image: " << output_path << '\n';
        return -1;
    }
    std::cout << "Image processing complete. Output saved to: " << output_path << std::endl;

    demo::show_image("draw_image", draw_image, show_windows);

    return 0;
}

int predict_video(
    const Global::GereralConfig &config, const std::string &video_path,
    const std::string &output_stem, bool show_windows)
{
    // 检测尾随
    tailgating::RegionDetectors tailgating_regions(config.tailgating_regions, &std::cout);

    const auto suffix = tailgating_regions.output_suffix();
    std::string output_path = output_stem +
                              std::string(suffix.empty() ? "--predict" : suffix) + ".mp4";
    std::cout << "save predict video to " << output_path << std::endl;

    // 1. 初始化 YOLO 推理
    auto inference = demo::make_inference(config.detect_config);

    // 2. 打开输入视频
    auto cap = demo::open_video(video_path);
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
    auto writer = demo::open_video_writer(output_path, fps, cv::Size(frame_width, frame_height));
    if (!writer.isOpened())
    {
        std::cout << "Error: Could not open VideoWriter for: " << output_path << std::endl;
        return -1;
    }

    cv::Mat frame;
    int frame_count = 0;
    std::cout << "Start processing video..." << std::endl;

    // 4. 循环读取视频帧
    while (cap.read(frame))
    {
        if (frame.empty())
        {
            break; // 视频结束
        }

        const int frame_number = frame_count + 1;
        const std::string frame_label = "Frame: " + std::to_string(frame_number);
        std::cout << frame_label << std::endl;

        // 进行目标检测
        auto detect_boxes = infer_with_timing(inference, frame, config.detect_config);
        std::cout << "detect_boxes size: " << detect_boxes.size() << std::endl;

        // 记录帧ID
        for (auto &box : detect_boxes)
        {
            box.frame_id = frame_count;
        }

        // 将检测框绘制到当前帧上
        detect_utils::draw_detected_object(frame, detect_boxes);

        // 检测尾随
        const auto regions = tailgating_regions.detect(frame.size(), detect_boxes, frame_number);
        tailgating_regions.draw(frame, regions, 32);
        detect_utils::draw_geometry_label(frame, frame_label, cv::Point(10, 30), cv::Scalar(255, 255, 255), 0.8, 2, 5);

        // 将处理后的帧写入输出视频文件
        writer.write(frame);

        if (demo::show_video_frame("Video Inference", frame, show_windows))
        {
            std::cout << "Video processing interrupted by user." << std::endl;
            break;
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
    demo::close_windows(show_windows);

    std::cout << "Video processing complete. Output saved to: " << output_path << std::endl;
    return 0;
}

int track_video(
    const Global::GereralConfig &config,
    const std::string &video_path,
    const std::string &output_stem,
    bool enable_multi_class_tracking,
    bool enable_line_detection,
    bool show_windows)
{
    // 检测尾随
    tailgating::RegionDetectors tailgating_regions(config.tailgating_regions, &std::cout);

    std::string output_path = output_stem + "--track" +
                              (enable_multi_class_tracking ? "--in_multi_class" : "--in_single_class") +
                              std::string(tailgating_regions.output_suffix()) + ".mp4";
    std::cout << "save track video to " << output_path << std::endl;

    // 追踪id 和追踪结果
    std::map<std::uint64_t, DetectResult> track_id2track_context;
    size_t detect_box_max_history_len = 30;

    // 1. 初始化 YOLO 推理
    auto inference = demo::make_inference(config.detect_config);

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
    auto cap = demo::open_video(video_path);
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
    auto writer = demo::open_video_writer(output_path, fps, cv::Size(frame_width, frame_height));
    if (!writer.isOpened())
    {
        std::cout << "Error: Could not open VideoWriter for: " << output_path << std::endl;
        return -1;
    }

    cv::Mat frame;
    int frame_count = 0;
    using FrameClock = std::chrono::steady_clock;
    const auto stream_start = FrameClock::now();
    auto frame_timestamp = stream_start;
    std::cout << "Start processing video..." << std::endl;

    // 5. 循环读取视频帧
    while (cap.read(frame))
    {
        if (frame.empty())
        {
            break; // 视频结束
        }
        // 所有区域共用同一取帧时间，同一时钟刻度内取得的帧也有递增的时间戳。
        frame_timestamp = std::max(FrameClock::now(), frame_timestamp + FrameClock::duration{1});

        const int frame_number = frame_count + 1;
        const std::string frame_label = "Frame: " + std::to_string(frame_number);
        std::cout << frame_label << std::endl;

        // 进行目标检测
        auto detect_boxes = infer_with_timing(inference, frame, config.detect_config);
        std::cout << "detect_boxes size: " << detect_boxes.size() << std::endl;

        // 记录帧ID
        for (auto &box : detect_boxes)
        {
            box.frame_id = frame_count;
        }

        if (config.filter_person_on_bicycle_config.enable)
        {
            detect_boxes = detect_utils::filter_target_on_ref(
                detect_boxes,
                config.filter_person_on_bicycle_config.target_id,
                config.filter_person_on_bicycle_config.ref_id,
                config.filter_person_on_bicycle_config.threshold,
                config.filter_person_on_bicycle_config.use_ioa
            );
            std::cout << "after filter_target_on_ref detect boxes size: " << detect_boxes.size() << std::endl;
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
                box.track_id = tracklet.track_id_;
                box.class_id = tracklet.class_id_;
                box.class_name = inference.classes_[box.class_id];
                box.confidence = tracklet.score_;
                box.left = tracklet.tlwh_[0];
                box.top = tracklet.tlwh_[1];
                box.right = tracklet.tlwh_[0] + tracklet.tlwh_[2];
                box.bottom = tracklet.tlwh_[1] + tracklet.tlwh_[3];

                // 使用原始检测框, 只是添加 track_id
                // auto box = detect_boxes[tracklet.target_id_];
                // box.track_id = tracklet.track_id_;

                track_boxes.push_back(box);
            }

            // 删除丢失的 id
            for (const auto &removedTracklet : removedTracklets)
            {
                track_id2track_context.erase(removedTracklet.track_id_);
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
                    box.track_id = tracklet.track_id_;
                    box.class_id = tracklet.class_id_;
                    box.class_name = inference.classes_[box.class_id];
                    box.confidence = tracklet.score_;
                    box.left = tracklet.tlwh_[0];
                    box.top = tracklet.tlwh_[1];
                    box.right = tracklet.tlwh_[0] + tracklet.tlwh_[2];
                    box.bottom = tracklet.tlwh_[1] + tracklet.tlwh_[3];

                    // 使用原始检测框, 只是添加 track_id
                    // auto box = detect_boxes[tracklet.target_id_];
                    // box.track_id = tracklet.track_id_;

                    track_boxes.push_back(box);
                }

                // 删除丢失的 id
                for (const auto &removedTracklet : removedTracklets)
                {
                    track_id2track_context.erase(removedTracklet.track_id_);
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

        // 检测尾随
        const double seconds = std::chrono::duration<double>(frame_timestamp - stream_start).count();
        const auto regions = tailgating_regions.detect_tracked_frame(frame.size(), track_boxes, frame_number, seconds);
        tailgating_regions.draw(frame, regions, enable_line_detection ? 96 : 32);

        if (enable_line_detection)
        {
            // 绘制检测线
            cv::line(frame, detect_points[0], detect_points[1], {0, 0, 255}, 2, cv::LINE_AA);

            cv::putText(frame, "in_number: " + std::to_string(in_number), cv::Point(10, 60), cv::FONT_HERSHEY_SIMPLEX, 1, {0, 69, 255}, 2);
            cv::putText(frame, "out_number: " + std::to_string(out_number), cv::Point(10, 90), cv::FONT_HERSHEY_SIMPLEX, 1, {0, 69, 255}, 2);
        }
        detect_utils::draw_geometry_label(frame, frame_label, cv::Point(10, 30), cv::Scalar(255, 255, 255), 0.8, 2, 5);

        // 将处理后的帧写入输出视频文件
        writer.write(frame);

        if (demo::show_video_frame("Video Inference", frame, show_windows))
        {
            std::cout << "Video processing interrupted by user." << std::endl;
            break;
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
    demo::close_windows(show_windows);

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
        bool show_windows = demo::gui_available;
        bool multi_class_tracking = false;
        bool line_detection = false;
        bool tailgating = false;
    };

    void print_usage(std::string_view program)
    {
        std::cout << "Usage: " << program << " --mode <mode> [options]\n"
                  << "Modes: predict_image, predict_video, track_video, filter_boxes, cv_math\n"
                  << "  --model-config <path>  Model configuration JSON, required except for cv_math\n"
                  << "  --input <path>         Image/video file or directory (non-recursive), required except for cv_math\n"
                  << "                         filter_boxes requires a single image file\n"
                  << "  --multi-class-tracking  Use one tracker per class (track_video only)\n"
                  << "  --line-detection      Enable line-crossing counts (track_video only)\n"
                  << "  --tailgating          Run enabled security regions (passage_timing regions require track_video)\n"
                  << "  --no-gui              " << (demo::gui_available ? "Skip display windows and key waits" : "Accepted for compatibility (headless build)") << "\n"
                  << "  --help, -h            Show this help\n";
    }

    CliOptions parse_options(int argc, char *argv[])
    {
        CliOptions options;
        if (argc > 1 && argv[1][0] != '-')
        {
            options.mode = argv[1];
            if (options.mode == "cv_math" && argc == 2)
            {
                return options;
            }
            if (argc < 4 || argc > (options.mode == "track_video" ? 6 : 4))
            {
                throw std::invalid_argument("Invalid positional arguments; see --help");
            }
            options.model_config_path = argv[2];
            options.input_path = argv[3];
            if (argc > 4)
            {
                const std::string_view value = argv[4];
                if (value != "0" && value != "1")
                {
                    throw std::invalid_argument("Multi-class tracking must be 0 or 1");
                }
                options.multi_class_tracking = value == "1";
            }
            if (argc > 5)
            {
                const std::string_view value = argv[5];
                if (value != "0" && value != "1")
                {
                    throw std::invalid_argument("Line detection must be 0 or 1");
                }
                options.line_detection = value == "1";
            }
            return options;
        }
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
            if (i + 1 == argc || argv[i + 1][0] == '\0' || std::string_view(argv[i + 1]).substr(0, 2) == "--")
            {
                throw std::invalid_argument("Missing value for " + std::string(option));
            }
            *value = argv[++i];
        }
        return options;
    }

    /**
     * @brief 收集目录当前层与运行模式匹配的媒体文件，按路径排序。
     * @param[in] directory 输入目录。
     * @param[in] image_mode true 为图片检测，false 为普通视频检测或跟踪。
     * @return 匹配的普通文件路径，扩展名匹配时忽略大小写。
     */
    std::vector<fs::path> collect_media_files(const fs::path &directory, bool image_mode)
    {
        static const std::vector<std::string_view> image_extensions = {
            ".jpg", ".jpeg", ".png", ".bmp", ".tif", ".tiff", ".webp",
            ".jp2", ".pbm", ".pgm", ".ppm", ".pnm"};
        static const std::vector<std::string_view> video_extensions = {
            ".mp4", ".avi", ".mov", ".mkv", ".m4v", ".mpg", ".mpeg", ".wmv",
            ".ts", ".mts", ".m2ts", ".flv", ".webm", ".asf", ".3gp"};
        const auto &extensions = image_mode ? image_extensions : video_extensions;

        std::vector<fs::path> files;
        for (const auto &entry : fs::directory_iterator(directory))
        {
            if (!entry.is_regular_file())
            {
                continue;
            }
            auto extension = entry.path().extension().string();
            std::transform(extension.begin(), extension.end(), extension.begin(),
                           [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            if (std::find(extensions.begin(), extensions.end(), extension) != extensions.end())
            {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
        return files;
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
        const fs::path input_path(options.input_path);
        const bool is_directory = fs::is_directory(input_path);
        if (is_directory && filter_boxes)
        {
            throw std::invalid_argument("filter_boxes requires a single image file");
        }
        if (!is_directory && !fs::is_regular_file(input_path))
        {
            throw std::invalid_argument("Input file or directory not found: " + options.input_path);
        }

        auto config = Global::read_config(options.model_config_path);
        if (config.detect_config.model_path.empty())
        {
            throw std::runtime_error("Missing model_path in configuration: " + options.model_config_path);
        }
        if (!fs::is_regular_file(config.detect_config.model_path))
        {
            throw std::runtime_error("Model file not found: " + config.detect_config.model_path);
        }
        if (!options.tailgating)
        {
            config.tailgating_regions.clear();
        }
        else if (config.tailgating_regions.empty())
        {
            throw std::invalid_argument("--tailgating requires at least one valid, enabled region in " + options.model_config_path);
        }
        else if (mode != "track_video")
        {
            const auto needs_tracking = [](const auto &region) {
                return std::holds_alternative<tailgating::PassageTimingConfig>(region.second);
            };
            auto &regions = config.tailgating_regions;
            if (std::all_of(regions.cbegin(), regions.cend(), needs_tracking))
            {
                throw std::invalid_argument("passage_timing requires --mode track_video");
            }
            for (auto region = regions.begin(); region != regions.end();)
            {
                if (!needs_tracking(*region))
                {
                    ++region;
                    continue;
                }
                std::cout << '[' << region->first << "] Skipping passage_timing region (requires --mode track_video)\n";
                region = regions.erase(region);
            }
        }
        if (filter_boxes)
        {
            detect_utils::test_filter_boxes_by_polygon(options.show_windows);
            detect_utils::test_calc_polygons_iou(options.show_windows);
        }

        const auto process_file = [&](const fs::path &file, const std::string &output_stem) {
            if (image_mode)
            {
                return predict_image(config, file.string(), output_stem, filter_boxes, options.show_windows);
            }
            if (mode == "predict_video")
            {
                return predict_video(config, file.string(), output_stem, options.show_windows);
            }
            return track_video(config, file.string(), output_stem, options.multi_class_tracking,
                               options.line_detection, options.show_windows);
        };

        if (!is_directory)
        {
            return process_file(input_path, input_path.stem().string());
        }

        // 在开始处理前收集文件，避免当前运行生成的输出被加入待处理列表。
        const auto files = collect_media_files(input_path, image_mode);
        if (files.empty())
        {
            throw std::invalid_argument("No supported " + std::string(image_mode ? "image" : "video") +
                                        " files in directory: " + options.input_path);
        }

        // 输入目录与工作目录相同时，把结果放入子目录，避免覆盖待处理的原始媒体。
        fs::path output_directory;
        if (fs::equivalent(input_path, fs::current_path()))
        {
            output_directory = "batch-output";
            fs::create_directories(output_directory);
        }

        std::size_t failed = 0;
        for (std::size_t i = 0; i < files.size(); ++i)
        {
            const auto &file = files[i];
            std::cout << '[' << i + 1 << '/' << files.size() << "] Processing: " << file.string() << '\n';
            try
            {
                // 保留原扩展名，避免不同格式的同名媒体覆盖彼此的输出。
                if (process_file(file, (output_directory / file.filename()).string()) != 0)
                {
                    ++failed;
                    std::cerr << "Failed to process: " << file.string() << '\n';
                }
            }
            catch (const std::exception &error)
            {
                ++failed;
                std::cerr << "Failed to process " << file.string() << ": " << error.what() << '\n';
            }
        }
        std::cout << "Directory processing complete. Succeeded: " << files.size() - failed
                  << ", Failed: " << failed << '\n';
        return failed == 0 ? 0 : 1;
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

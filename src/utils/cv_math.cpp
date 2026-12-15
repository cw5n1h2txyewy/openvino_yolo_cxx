#include <opencv2/opencv.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include "cv_math.hpp"

namespace detect_utils
{

    /**
     * @brief 计算两个二维点之间的距离
     * @param point1 第一个点
     * @param point2 第二个点
     * @return 返回两点之间的距离（double类型）
     */
    double calc_point_distance(
        const cv::Point2d &point1,
        const cv::Point2d &point2)
    {
        const double dx = point2.x - point1.x;
        const double dy = point2.y - point1.y;

        const double dist = std::hypot(dx, dy);

        // 防止出现 -0.0 或非常接近 0 的浮点误差
        if (std::abs(dist) < eps)
        {
            return 0.0;
        }

        return dist;
    }

    void test_calc_point_distance()
    {
        std::cout << "===================== test_calc_point_distance =====================" << std::endl;
        cv::Point2d a(0.0, 0.0);
        cv::Point2d b(-0.0, -0.0);
        double d = calc_point_distance(a, b);
        std::cout << "a(" << a.x << ", " << a.y << ") and b(" << b.x << ", " << b.y << ")" << " distance: " << d << std::endl;
        // a(0, 0) and b(-0, -0) distance: 0

        a = cv::Point2d(0.0, 0.0);
        b = cv::Point2d(1.0, 0.0);
        d = calc_point_distance(a, b);
        std::cout << "a(" << a.x << ", " << a.y << ") and b(" << b.x << ", " << b.y << ")" << " distance: " << d << std::endl;
        // a(0, 0) and b(1, -0) distance: 1

        a = cv::Point2d(0.0, 0.0);
        b = cv::Point2d(1.0, 1.0);
        d = calc_point_distance(a, b);
        std::cout << "a(" << a.x << ", " << a.y << ") and b(" << b.x << ", " << b.y << ")" << " distance: " << d << std::endl;
        // a(0, 0) and b(1, 1) distance: 1.41421

        std::cout << "===================== test_calc_point_distance =====================" << std::endl
                  << std::endl;
    }

    /**
     * @brief 计算线段（segment_start -> segment_end）与点 point 之间的距离
     * @param segment_start 线段的起点
     * @param segment_end 线段的终点
     * @param point 要计算距离的点
     * @param projection_mode 投影模式，有 InfiniteLine 和 ClampToSegment 两种
     * @return 返回线段与点之间的距离（double类型）
     */
    double calc_segment_point_distance(
        const cv::Point2d &segment_start,
        const cv::Point2d &segment_end,
        const cv::Point2d &point,
        const ProjectionMode projection_mode)
    {
        const double vx = segment_end.x - segment_start.x;
        const double vy = segment_end.y - segment_start.y;

        const double wx = point.x - segment_start.x;
        const double wy = point.y - segment_start.y;

        const double segment_length_squared = vx * vx + vy * vy;

        // 线段退化为一个点，此时无法定义所在直线
        if (segment_length_squared < eps)
        {
            const double distance = std::hypot(wx, wy);
            return distance < eps ? 0.0 : distance;
        }

        // point 在线段所在直线上的投影参数
        double t = (wx * vx + wy * vy) / segment_length_squared;

        if (projection_mode == ProjectionMode::ClampToSegment)
        {
            t = std::clamp(t, 0.0, 1.0);
        }

        const cv::Point2d projection(
            segment_start.x + t * vx,
            segment_start.y + t * vy);

        const double distance = std::hypot(
            point.x - projection.x,
            point.y - projection.y);

        // 清除接近 0 的误差，同时避免输出 -0.0
        return distance < eps ? 0.0 : distance;
    }

    void test_calc_segment_point_distance()
    {
        std::cout << "===================== test_calc_segment_point_distance =====================" << std::endl;
        cv::Point2d point(0.0, 0.0);
        cv::Point2d segment_start(0.0, 0.0);
        cv::Point2d segment_end(0.0, 0.0);
        double d = calc_segment_point_distance(segment_start, segment_end, point);
        std::cout << "point(" << point.x << ", " << point.y << ") to segment_start(" << segment_start.x << ", " << segment_start.y << ") and segment_end(" << segment_end.x << ", " << segment_end.y << ")"
                  << " distance: " << d << " mode: InfiniteLine" << std::endl;
        d = calc_segment_point_distance(segment_start, segment_end, point, ProjectionMode::ClampToSegment);
        std::cout << "point(" << point.x << ", " << point.y << ") to segment_start(" << segment_start.x << ", " << segment_start.y << ") and segment_end(" << segment_end.x << ", " << segment_end.y << ")"
                  << " distance: " << d << " mode: ClampToSegment" << std::endl;
        // point(0, 0) to segment_start(0, 0) and segment_end(0, 0) distance: 0 mode: InfiniteLine
        // point(0, 0) to segment_start(0, 0) and segment_end(0, 0) distance: 0 mode: ClampToSegment

        point = cv::Point2d(0.0, 2.0);
        segment_start = cv::Point2d(0.0, 0.0);
        segment_end = cv::Point2d(1.0, 0.0);
        d = calc_segment_point_distance(segment_start, segment_end, point);
        std::cout << "point(" << point.x << ", " << point.y << ") to segment_start(" << segment_start.x << ", " << segment_start.y << ") and segment_end(" << segment_end.x << ", " << segment_end.y << ")"
                  << " distance: " << d << " mode: InfiniteLine" << std::endl;
        d = calc_segment_point_distance(segment_start, segment_end, point, ProjectionMode::ClampToSegment);
        std::cout << "point(" << point.x << ", " << point.y << ") to segment_start(" << segment_start.x << ", " << segment_start.y << ") and segment_end(" << segment_end.x << ", " << segment_end.y << ")"
                  << " distance: " << d << " mode: ClampToSegment" << std::endl;
        // point(0, 2) to segment_start(0, 0) and segment_end(1, 0) distance: 2 mode: InfiniteLine
        // point(0, 2) to segment_start(0, 0) and segment_end(1, 0) distance: 2 mode: ClampToSegment

        point = cv::Point2d(0.0, 2.0);
        segment_start = cv::Point2d(1.0, 0.0);
        segment_end = cv::Point2d(2.0, 0.0);
        d = calc_segment_point_distance(segment_start, segment_end, point);
        std::cout << "point(" << point.x << ", " << point.y << ") to segment_start(" << segment_start.x << ", " << segment_start.y << ") and segment_end(" << segment_end.x << ", " << segment_end.y << ")"
                  << " distance: " << d << " mode: InfiniteLine" << std::endl;
        d = calc_segment_point_distance(segment_start, segment_end, point, ProjectionMode::ClampToSegment);
        std::cout << "point(" << point.x << ", " << point.y << ") to segment_start(" << segment_start.x << ", " << segment_start.y << ") and segment_end(" << segment_end.x << ", " << segment_end.y << ")"
                  << " distance: " << d << " mode: ClampToSegment" << std::endl;
        // point(0, 2) to segment_start(1, 0) and segment_end(2, 0) distance: 2 mode: InfiniteLine
        // point(0, 2) to segment_start(1, 0) and segment_end(2, 0) distance: 2.23607 mode: ClampToSegment

        std::cout << "===================== test_calc_segment_point_distance =====================" << std::endl
                  << std::endl;
    }

    /**
     * @brief 计算二维叉乘（Cross Product）在 Z 轴方向的标量值，等价于向量 (segment_end - segment_start) x (point - segment_start)
     *        结果 > 0 表示 point 在有向线段（segment_start -> segment_end）的左侧，< 0 表示在右侧，= 0 表示三点共线
     * @param segment_start 有向线段的起点
     * @param segment_end 有向线段的终点
     * @param point 参与叉乘的点
     * @return 返回叉积在Z轴方向的标量值（double类型）
     */
    double cross(
        const cv::Point2d &segment_start,
        const cv::Point2d &segment_end,
        const cv::Point2d &point)
    {
        // 向量 (segment_end - segment_start) x (point - segment_start)
        return (segment_end.x - segment_start.x) * (point.y - segment_start.y) -
               (segment_end.y - segment_start.y) * (point.x - segment_start.x);
    }

    /**
     * @brief 判断点 point 是否位于线段（segment_start -> segment_end）上（含端点，容差 eps）
     * @param segment_start 线段的起点
     * @param segment_end 线段的终点
     * @param point 要判断的点
     * @return 返回点 point 是否在线段上（bool类型）
     */
    bool on_segment(
        const cv::Point2d &segment_start,
        const cv::Point2d &segment_end,
        const cv::Point2d &point)
    {
        return std::abs(cross(segment_start, segment_end, point)) < eps &&
               point.x >= std::min(segment_start.x, segment_end.x) - eps &&
               point.x <= std::max(segment_start.x, segment_end.x) + eps &&
               point.y >= std::min(segment_start.y, segment_end.y) - eps &&
               point.y <= std::max(segment_start.y, segment_end.y) + eps;
    }

    /**
     * @brief 判断两条线段是否相交
     *        核心思想是：如果两条线段相交，那么其中一条线段的两个端点，必然分布在另一条线段所在直线的两侧。
     * @param segment1_start 线段1的起点
     * @param segment1_end 线段1的终点
     * @param segment2_start 线段2的起点
     * @param segment2_end 线段2的终点
     * @return 返回两条线段是否相交（bool类型）
     */
    bool segments_intersect(
        const cv::Point2d &segment1_start,
        const cv::Point2d &segment1_end,
        const cv::Point2d &segment2_start,
        const cv::Point2d &segment2_end)
    {
        // 这里利用了 cross 函数的“方向判断”特性：
        //   c1 和 c2 代表了点 segment2_start 和 segment2_end 分别位于有向直线 segment1 的哪一侧（左侧为正，右侧为负）。
        //   c3 和 c4 代表了点 segment1_start 和 segment1_end 分别位于有向直线 segment2 的哪一侧。
        const double c1 = cross(segment1_start, segment1_end, segment2_start);
        const double c2 = cross(segment1_start, segment1_end, segment2_end);
        const double c3 = cross(segment2_start, segment2_end, segment1_start);
        const double c4 = cross(segment2_start, segment2_end, segment1_end);

        // 一般相交
        // 这是跨立实验的标准形态。
        // 如果 segment2_start 和 segment2_end 在直线 segment1 的两侧，那么 c1 和 c2 必定符号相反（一正一负）。
        // 因此它们的乘积必定 < 0
        // 同理，必须同时也满足 segment1_start 和 segment1_end 在直线 segment2 的两侧。
        if ((c1 * c2 < -eps) && (c3 * c4 < -eps))
        {
            return true;
        }

        // 边界条件判定 (非规范相交)
        // 共线或端点接触
        if (std::abs(c1) < eps && on_segment(segment1_start, segment1_end, segment2_start))
            return true;
        if (std::abs(c2) < eps && on_segment(segment1_start, segment1_end, segment2_end))
            return true;
        if (std::abs(c3) < eps && on_segment(segment2_start, segment2_end, segment1_start))
            return true;
        if (std::abs(c4) < eps && on_segment(segment2_start, segment2_end, segment1_end))
            return true;

        return false;
    }

    void test_segments_intersect(bool show_windows)
    {
        std::cout << "===================== test_calc_polygons_iou =====================" << std::endl;

        std::vector<cv::Point2d> line1 = {cv::Point2d(200, 600), cv::Point2d(600, 200)};
        std::vector<cv::Point2d> line2 = {cv::Point2d(200, 200), cv::Point2d(600, 600)};
        std::vector<cv::Point2d> line3 = {cv::Point2d(0, 400), cv::Point2d(200, 600)};
        std::vector<cv::Point2d> line4 = {cv::Point2d(400, 200), cv::Point2d(500, 300)};
        std::vector<cv::Point2d> line5 = {cv::Point2d(100, 700), cv::Point2d(400, 400)};
        std::vector<cv::Point2d> line6 = {cv::Point2d(300, 700), cv::Point2d(400, 600)};

        auto line1_2_is_intersect = segments_intersect(line1[0], line1[1], line2[0], line2[1]);
        std::cout << "line1 and line2 is intersect: " << line1_2_is_intersect << std::endl; //

        auto line1_3_is_intersect = segments_intersect(line1[0], line1[1], line3[0], line3[1]);
        std::cout << "line1 and line3 is intersect: " << line1_3_is_intersect << std::endl; //

        auto line1_4_is_intersect = segments_intersect(line1[0], line1[1], line4[0], line4[1]);
        std::cout << "line1 and line4 is intersect: " << line1_4_is_intersect << std::endl; //

        auto line1_5_is_intersect = segments_intersect(line1[0], line1[1], line5[0], line5[1]);
        std::cout << "line1 and line5 is intersect: " << line1_5_is_intersect << std::endl; //

        auto line1_6_is_intersect = segments_intersect(line1[0], line1[1], line6[0], line6[1]);
        std::cout << "line1 and line6 is intersect: " << line1_6_is_intersect << std::endl; //

        cv::Mat test_img = cv::Mat::zeros(800, 1000, CV_8UC3);

        cv::line(test_img, line1[0], line1[1], cv::Scalar(255, 245, 0), 4);
        cv::putText(test_img, "line1", line1[0], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(255, 245, 0), 1, cv::LINE_AA);
        cv::line(test_img, line2[0], line2[1], cv::Scalar(205, 90, 106), 2);
        cv::putText(test_img, "line2", line2[0], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 90, 106), 1, cv::LINE_AA);
        cv::line(test_img, line3[0], line3[1], cv::Scalar(0, 238, 0), 2);
        cv::putText(test_img, "line3", line3[0], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 238, 0), 1, cv::LINE_AA);
        cv::line(test_img, line4[0], line4[1], cv::Scalar(62, 255, 192), 2);
        cv::putText(test_img, "line4", line4[0], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(62, 255, 192), 1, cv::LINE_AA);
        cv::line(test_img, line5[0], line5[1], cv::Scalar(0, 255, 255), 1);
        cv::putText(test_img, "line5", line5[0], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 255, 255), 1, cv::LINE_AA);
        cv::line(test_img, line6[0], line6[1], cv::Scalar(34, 34, 178), 2);
        cv::putText(test_img, "line6", line6[0], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(34, 34, 178), 1, cv::LINE_AA);

        cv::putText(test_img, "line1 and line2 is intersect: " + std::to_string(line1_2_is_intersect),
                    cv::Point(700, 100), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);
        cv::putText(test_img, "line1 and line3 is intersect: " + std::to_string(line1_3_is_intersect),
                    cv::Point(700, 120), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);
        cv::putText(test_img, "line1 and line4 is intersect: " + std::to_string(line1_4_is_intersect),
                    cv::Point(700, 140), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);
        cv::putText(test_img, "line1 and line5 is intersect: " + std::to_string(line1_5_is_intersect),
                    cv::Point(700, 160), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);
        cv::putText(test_img, "line1 and line6 is intersect: " + std::to_string(line1_6_is_intersect),
                    cv::Point(700, 180), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);

        cv::imwrite("test_segments_intersect.jpg", test_img);
        std::cout << "Saved test_segments_intersect.jpg" << std::endl;

        if (show_windows)
        {
            cv::imshow("test_segments_intersect", test_img);
            cv::waitKey(0);
        }

        std::cout << "===================== test_calc_polygons_iou =====================" << std::endl
                  << std::endl;
    }

    /**
     * @brief 计算两个点之间的角度
     * @param segment_start 起始点
     * @param segment_end 终止点
     * @param coord_system 坐标系类型（OpenCV或Math）
     * @return 返回角度（度）
     */
    double calc_segment_angle(
        const cv::Point2d &segment_start,
        const cv::Point2d &segment_end,
        const CoordSystem coord_system)
    {
        const double dx = segment_end.x - segment_start.x;
        double dy = segment_end.y - segment_start.y;

        if (coord_system == CoordSystem::Math)
        {
            dy = -dy;
        }

        // 线段长度为 0，角度无意义，这里统一返回 0
        if (std::abs(dx) < eps && std::abs(dy) < eps)
        {
            return 0.0;
        }

        double angle = std::atan2(dy, dx) * 180.0 / CV_PI;

        // 归一化到 [0, 360)
        angle = std::fmod(angle + 360.0, 360.0);

        // 处理 -0.0、极小误差、接近 360 的情况
        if (std::abs(angle) < eps || std::abs(angle - 360.0) < eps)
        {
            angle = 0.0;
        }

        return angle;
    }

    void test_calc_segment_angle(bool show_windows)
    {
        std::cout << "===================== test_calc_segment_angle =========" << std::endl;

        std::vector<cv::Point2d> line1 = {cv::Point2d(300, 300), cv::Point2d(500, 300)};
        std::vector<cv::Point2d> line2 = {cv::Point2d(300, 300), cv::Point2d(500, 100)};
        std::vector<cv::Point2d> line3 = {cv::Point2d(300, 300), cv::Point2d(300, 100)};
        std::vector<cv::Point2d> line4 = {cv::Point2d(300, 300), cv::Point2d(100, 100)};
        std::vector<cv::Point2d> line5 = {cv::Point2d(300, 300), cv::Point2d(100, 300)};
        std::vector<cv::Point2d> line6 = {cv::Point2d(300, 300), cv::Point2d(100, 500)};
        std::vector<cv::Point2d> line7 = {cv::Point2d(300, 300), cv::Point2d(300, 500)};
        std::vector<cv::Point2d> line8 = {cv::Point2d(300, 300), cv::Point2d(500, 500)};

        auto line1_cv_coord_angle = calc_segment_angle(line1[0], line1[1]);
        auto line1_math_coord_angle = calc_segment_angle(line1[0], line1[1], CoordSystem::Math);
        std::cout << "line1 cv_coord_angle: " << line1_cv_coord_angle << ", math_coord_angle: " << line1_math_coord_angle << std::endl;

        auto line2_cv_coord_angle = calc_segment_angle(line2[0], line2[1]);
        auto line2_math_coord_angle = calc_segment_angle(line2[0], line2[1], CoordSystem::Math);
        std::cout << "line2 cv_coord_angle: " << line2_cv_coord_angle << ", math_coord_angle: " << line2_math_coord_angle << std::endl;

        auto line3_cv_coord_angle = calc_segment_angle(line3[0], line3[1]);
        auto line3_math_coord_angle = calc_segment_angle(line3[0], line3[1], CoordSystem::Math);
        std::cout << "line3 cv_coord_angle: " << line3_cv_coord_angle << ", math_coord_angle: " << line3_math_coord_angle << std::endl;

        auto line4_cv_coord_angle = calc_segment_angle(line4[0], line4[1]);
        auto line4_math_coord_angle = calc_segment_angle(line4[0], line4[1], CoordSystem::Math);
        std::cout << "line4 cv_coord_angle: " << line4_cv_coord_angle << ", math_coord_angle: " << line4_math_coord_angle << std::endl;

        auto line5_cv_coord_angle = calc_segment_angle(line5[0], line5[1]);
        auto line5_math_coord_angle = calc_segment_angle(line5[0], line5[1], CoordSystem::Math);
        std::cout << "line5 cv_coord_angle: " << line5_cv_coord_angle << ", math_coord_angle: " << line5_math_coord_angle << std::endl;

        auto line6_cv_coord_angle = calc_segment_angle(line6[0], line6[1]);
        auto line6_math_coord_angle = calc_segment_angle(line6[0], line6[1], CoordSystem::Math);
        std::cout << "line6 cv_coord_angle: " << line6_cv_coord_angle << ", math_coord_angle: " << line6_math_coord_angle << std::endl;

        auto line7_cv_coord_angle = calc_segment_angle(line7[0], line7[1]);
        auto line7_math_coord_angle = calc_segment_angle(line7[0], line7[1], CoordSystem::Math);
        std::cout << "line7 cv_coord_angle: " << line7_cv_coord_angle << ", math_coord_angle: " << line7_math_coord_angle << std::endl;

        auto line8_cv_coord_angle = calc_segment_angle(line8[0], line8[1]);
        auto line8_math_coord_angle = calc_segment_angle(line8[0], line8[1], CoordSystem::Math);
        std::cout << "line8 cv_coord_angle: " << line8_cv_coord_angle << ", math_coord_angle: " << line8_math_coord_angle << std::endl;

        cv::Mat test_img = cv::Mat::zeros(800, 1400, CV_8UC3);

        cv::line(test_img, line1[0], line1[1], cv::Scalar(255, 245, 0), 2);
        cv::putText(test_img, "line1", line1[1], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(255, 245, 0), 1, cv::LINE_AA);
        cv::line(test_img, line2[0], line2[1], cv::Scalar(205, 90, 106), 2);
        cv::putText(test_img, "line2", line2[1], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 90, 106), 1, cv::LINE_AA);
        cv::line(test_img, line3[0], line3[1], cv::Scalar(0, 238, 0), 2);
        cv::putText(test_img, "line3", line3[1], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 238, 0), 1, cv::LINE_AA);
        cv::line(test_img, line4[0], line4[1], cv::Scalar(62, 255, 192), 2);
        cv::putText(test_img, "line4", line4[1], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(62, 255, 192), 1, cv::LINE_AA);
        cv::line(test_img, line5[0], line5[1], cv::Scalar(0, 255, 255), 2);
        cv::putText(test_img, "line5", line5[1], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 255, 255), 1, cv::LINE_AA);
        cv::line(test_img, line6[0], line6[1], cv::Scalar(34, 34, 178), 2);
        cv::putText(test_img, "line6", line6[1], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(34, 34, 178), 1, cv::LINE_AA);
        cv::line(test_img, line7[0], line7[1], cv::Scalar(255, 245, 0), 2);
        cv::putText(test_img, "line7", line7[1], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(139, 26, 85), 1, cv::LINE_AA);
        cv::line(test_img, line8[0], line8[1], cv::Scalar(205, 90, 106), 2);
        cv::putText(test_img, "line8", line8[1], cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(255, 0, 255), 1, cv::LINE_AA);

        cv::putText(test_img, "line1 cv_coord_angle: " + std::to_string(line1_cv_coord_angle) + ", math_coord_angle: " + std::to_string(line1_math_coord_angle),
                    cv::Point(600, 100), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);
        cv::putText(test_img, "line2 cv_coord_angle: " + std::to_string(line2_cv_coord_angle) + ", math_coord_angle: " + std::to_string(line2_math_coord_angle),
                    cv::Point(600, 120), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);
        cv::putText(test_img, "line3 cv_coord_angle: " + std::to_string(line3_cv_coord_angle) + ", math_coord_angle: " + std::to_string(line3_math_coord_angle),
                    cv::Point(600, 140), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);
        cv::putText(test_img, "line4 cv_coord_angle: " + std::to_string(line4_cv_coord_angle) + ", math_coord_angle: " + std::to_string(line4_math_coord_angle),
                    cv::Point(600, 160), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);
        cv::putText(test_img, "line5 cv_coord_angle: " + std::to_string(line5_cv_coord_angle) + ", math_coord_angle: " + std::to_string(line5_math_coord_angle),
                    cv::Point(600, 180), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);
        cv::putText(test_img, "line6 cv_coord_angle: " + std::to_string(line6_cv_coord_angle) + ", math_coord_angle: " + std::to_string(line6_math_coord_angle),
                    cv::Point(600, 200), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);
        cv::putText(test_img, "line7 cv_coord_angle: " + std::to_string(line7_cv_coord_angle) + ", math_coord_angle: " + std::to_string(line7_math_coord_angle),
                    cv::Point(600, 220), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);
        cv::putText(test_img, "line8 cv_coord_angle: " + std::to_string(line8_cv_coord_angle) + ", math_coord_angle: " + std::to_string(line8_math_coord_angle),
                    cv::Point(600, 240), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(205, 116, 24), 1, cv::LINE_AA);

        cv::imwrite("test_calc_segment_angle.jpg", test_img);
        std::cout << "Saved test_calc_segment_angle.jpg" << std::endl;

        if (show_windows)
        {
            cv::imshow("test_calc_segment_angle", test_img);
            cv::waitKey(0);
        }

        std::cout << "===================== test_calc_segment_angle =========" << std::endl
                  << std::endl;
    }

    /**
     * @brief 计算点 point 绕旋转中心 rotation_center 旋转后的新坐标
     * @param rotation_center 旋转中心
     * @param point 旋转前的点
     * @param rotation_angle 旋转角度（度）；正角度在 OpenCV 坐标系中顺时针旋转，在 Math 坐标系中逆时针旋转
     * @param coord_system 坐标系类型（OpenCV或Math）
     * @return 返回旋转后的点坐标
     */
    cv::Point2d calc_rotated_point(
        const cv::Point2d &rotation_center,
        const cv::Point2d &point,
        const double rotation_angle,
        const CoordSystem coord_system)
    {
        const double dx = point.x - rotation_center.x;
        const double dy = point.y - rotation_center.y;

        // OpenCV 的 y 轴向下，因此相同的正角度在画面上表现为顺时针旋转。
        // Math 模式沿用 calc_segment_angle 的约定，将角度取反后再在图像坐标中计算。
        const double angle = coord_system == CoordSystem::Math
                                 ? -rotation_angle
                                 : rotation_angle;
        const double radians = angle * CV_PI / 180.0;
        const double cos_angle = std::cos(radians);
        const double sin_angle = std::sin(radians);

        double rotated_dx = dx * cos_angle - dy * sin_angle;
        double rotated_dy = dx * sin_angle + dy * cos_angle;

        // 清除 90、180 度等常见角度产生的极小浮点误差。
        if (std::abs(rotated_dx) < eps)
        {
            rotated_dx = 0.0;
        }
        if (std::abs(rotated_dy) < eps)
        {
            rotated_dy = 0.0;
        }

        return {
            rotation_center.x + rotated_dx,
            rotation_center.y + rotated_dy};
    }

    void test_calc_rotated_point(bool show_windows)
    {
        std::cout << "===================== test_calc_rotated_point =====================" << std::endl;

        const cv::Point2d test_origin(100.0, 100.0);
        const cv::Point2d test_target(200.0, 100.0);
        const cv::Point2d opencv_90 = calc_rotated_point(
            test_origin,
            test_target,
            90.0,
            CoordSystem::OpenCV);
        const cv::Point2d math_90 = calc_rotated_point(
            test_origin,
            test_target,
            90.0,
            CoordSystem::Math);
        const cv::Point2d opencv_180 = calc_rotated_point(
            test_origin,
            test_target,
            180.0,
            CoordSystem::OpenCV);

        const auto is_near = [](const cv::Point2d &actual, const cv::Point2d &expected)
        {
            return calc_point_distance(actual, expected) < 1e-9;
        };

        CV_Assert(is_near(opencv_90, cv::Point2d(100.0, 200.0)));
        CV_Assert(is_near(math_90, cv::Point2d(100.0, 0.0)));
        CV_Assert(is_near(opencv_180, cv::Point2d(0.0, 100.0)));
        CV_Assert(std::abs(
                      calc_point_distance(test_origin, test_target) -
                      calc_point_distance(test_origin, opencv_90)) <
                  1e-9);

        std::cout << "Rotate center: (" << test_origin.x << ", " << test_origin.y << ")" << std::endl;
        std::cout << "Rotate target: (" << test_target.x << ", " << test_target.y << ")" << std::endl;
        std::cout << "OpenCV +90 degrees: (" << opencv_90.x << ", " << opencv_90.y << ")" << std::endl;
        std::cout << "Math +90 degrees: (" << math_90.x << ", " << math_90.y << ")" << std::endl;
        std::cout << "OpenCV +180 degrees: (" << opencv_180.x << ", " << opencv_180.y << ")" << std::endl;
        std::cout << "Numeric checks passed." << std::endl;

        cv::Mat test_img(700, 1200, CV_8UC3, cv::Scalar(30, 30, 30));
        const std::vector<double> angles = {45.0, 90.0, 180.0, -90.0};
        const std::vector<cv::Scalar> colors = {
            cv::Scalar(0, 215, 255),
            cv::Scalar(0, 255, 0),
            cv::Scalar(255, 180, 0),
            cv::Scalar(255, 0, 255)};

        const auto draw_rotation_examples = [&test_img, &angles, &colors](
                                                const cv::Point2d &origin,
                                                const CoordSystem coord_system,
                                                const std::string &title)
        {
            const cv::Point2d target(origin.x + 180.0, origin.y);

            cv::line(test_img, cv::Point(origin.x - 220, origin.y), cv::Point(origin.x + 220, origin.y), cv::Scalar(90, 90, 90), 1);
            cv::line(test_img, cv::Point(origin.x, origin.y - 220), cv::Point(origin.x, origin.y + 220), cv::Scalar(90, 90, 90), 1);
            cv::circle(test_img, origin, 185, cv::Scalar(70, 70, 70), 1, cv::LINE_AA);

            cv::line(test_img, origin, target, cv::Scalar(220, 220, 220), 3, cv::LINE_AA);
            cv::circle(test_img, target, 6, cv::Scalar(220, 220, 220), cv::FILLED, cv::LINE_AA);
            cv::putText(test_img, "start", target + cv::Point2d(8, -8), cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(220, 220, 220), 1, cv::LINE_AA);

            for (size_t i = 0; i < angles.size(); ++i)
            {
                const cv::Point2d rotated_point = calc_rotated_point(
                    origin,
                    target,
                    angles[i],
                    coord_system);

                cv::line(test_img, origin, rotated_point, colors[i], 2, cv::LINE_AA);
                cv::circle(test_img, rotated_point, 6, colors[i], cv::FILLED, cv::LINE_AA);
                cv::putText(
                    test_img,
                    std::to_string(static_cast<int>(angles[i])) + " deg",
                    rotated_point + cv::Point2d(8, -8),
                    cv::FONT_HERSHEY_SIMPLEX,
                    0.55,
                    colors[i],
                    1,
                    cv::LINE_AA);
            }

            cv::circle(test_img, origin, 7, cv::Scalar(0, 0, 255), cv::FILLED, cv::LINE_AA);
            cv::putText(test_img, title, cv::Point(origin.x - 180, 55), cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(255, 255, 255), 2, cv::LINE_AA);
        };

        draw_rotation_examples(cv::Point2d(300.0, 350.0), CoordSystem::OpenCV, "OpenCV: positive is clockwise");
        draw_rotation_examples(cv::Point2d(900.0, 350.0), CoordSystem::Math, "Math: positive is counter-clockwise");

        cv::imwrite("test_calc_rotated_point.jpg", test_img);
        std::cout << "Saved test_calc_rotated_point.jpg" << std::endl;

        if (show_windows)
        {
            cv::imshow("test_calc_rotated_point", test_img);
            cv::waitKey(0);
        }

        std::cout << "===================== test_calc_rotated_point =====================" << std::endl
                  << std::endl;
    }

    /**
     * @brief 计算一条线段的垂线
     *        垂线的起点为线段上选定的点（起点、终点或中点），垂线方向为线段的垂直方向（左侧或右侧），长度可指定
     * @param segment_start 线段的起点
     * @param segment_end 线段的终点
     * @param base_point_mode 垂线起点的选取方式：StartPoint（线段起点）、EndPoint（线段终点）或 MidPoint（线段中点）
     * @param direction 垂线方向：Left（左侧，对应垂直向量 (-dy, dx)）或 Right（右侧，对应垂直向量 (dy, -dx)）
     * @param length 垂线长度，默认为 1；传入负值时等价于沿相反方向延伸
     * @return 返回垂线的两个端点（std::pair），first 为垂线起点（即线段上选定的点），second 为垂线终点；
     *         线段退化为一个点时，垂线方向无定义，此时返回的两个端点均为该退化点
     */
    std::pair<cv::Point2d, cv::Point2d> calc_perpendicular_line(
        const cv::Point2d &segment_start,
        const cv::Point2d &segment_end,
        const PerpendicularBasePoint base_point_mode,
        const PerpendicularDirection direction,
        const double length)
    {
        cv::Point2d base_point = segment_start;
        if (base_point_mode == PerpendicularBasePoint::EndPoint)
        {
            base_point = segment_end;
        }
        else if (base_point_mode == PerpendicularBasePoint::MidPoint)
        {
            base_point = cv::Point2d(
                (segment_start.x + segment_end.x) * 0.5,
                (segment_start.y + segment_end.y) * 0.5);
        }

        const double dx = segment_end.x - segment_start.x;
        const double dy = segment_end.y - segment_start.y;

        const double segment_length_squared = dx * dx + dy * dy;

        // 线段退化为一个点，垂线方向无定义，返回长度为 0 的退化线段
        if (segment_length_squared < eps)
        {
            return {base_point, base_point};
        }

        // 单位化线段方向向量，保证垂线长度准确
        const double segment_length = std::sqrt(segment_length_squared);
        const double unit_dx = dx / segment_length;
        const double unit_dy = dy / segment_length;

        // 与 cross 函数“左侧为正”的约定保持一致：
        // Left  的垂线单位向量为 (-unit_dy, unit_dx)，此时 cross(segment_start, segment_end, 垂线终点) > 0
        // Right 的垂线单位向量为 (unit_dy, -unit_dx)，此时 cross(segment_start, segment_end, 垂线终点) < 0
        double perpendicular_dx = -unit_dy;
        double perpendicular_dy = unit_dx;

        if (direction == PerpendicularDirection::Right)
        {
            perpendicular_dx = -perpendicular_dx;
            perpendicular_dy = -perpendicular_dy;
        }

        double offset_x = perpendicular_dx * length;
        double offset_y = perpendicular_dy * length;

        // 清除 0、90 度等常见角度产生的极小浮点误差，同时避免输出 -0.0
        if (std::abs(offset_x) < eps)
        {
            offset_x = 0.0;
        }
        if (std::abs(offset_y) < eps)
        {
            offset_y = 0.0;
        }

        return {
            base_point,
            cv::Point2d(base_point.x + offset_x, base_point.y + offset_y)};
    }

    void test_calc_perpendicular_line(bool show_windows)
    {
        std::cout << "===================== test_calc_perpendicular_line =====================" << std::endl;

        const auto is_near = [](const cv::Point2d &actual, const cv::Point2d &expected)
        {
            return calc_point_distance(actual, expected) < 1e-9;
        };

        const auto print_result = [](const std::string &name, const std::pair<cv::Point2d, cv::Point2d> &result)
        {
            std::cout << name << ": (" << result.first.x << ", " << result.first.y << ") -> ("
                      << result.second.x << ", " << result.second.y << ")" << std::endl;
        };

        // ---------- 数值验证：水平线段（沿 +x 方向），左侧垂线方向为 (0, 1)，右侧为 (0, -1) ----------
        const cv::Point2d a(0.0, 0.0);
        const cv::Point2d b(1.0, 0.0);

        const auto default_perpendicular = calc_perpendicular_line(a, b);
        print_result("horizontal default (StartPoint, Left, length=1)", default_perpendicular);
        // horizontal default (StartPoint, Left, length=1): (0, 0) -> (0, 1)
        CV_Assert(is_near(default_perpendicular.first, a));
        CV_Assert(is_near(default_perpendicular.second, cv::Point2d(0.0, 1.0)));

        const auto start_left = calc_perpendicular_line(a, b, PerpendicularBasePoint::StartPoint, PerpendicularDirection::Left, 1.0);
        print_result("horizontal StartPoint, Left, length=1", start_left);
        // horizontal StartPoint, Left, length=1: (0, 0) -> (0, 1)
        CV_Assert(is_near(start_left.second, cv::Point2d(0.0, 1.0)));

        const auto start_right = calc_perpendicular_line(a, b, PerpendicularBasePoint::StartPoint, PerpendicularDirection::Right, 1.0);
        print_result("horizontal StartPoint, Right, length=1", start_right);
        // horizontal StartPoint, Right, length=1: (0, 0) -> (0, -1)
        CV_Assert(is_near(start_right.second, cv::Point2d(0.0, -1.0)));

        const auto end_left = calc_perpendicular_line(a, b, PerpendicularBasePoint::EndPoint, PerpendicularDirection::Left, 1.0);
        print_result("horizontal EndPoint, Left, length=1", end_left);
        // horizontal EndPoint, Left, length=1: (1, 0) -> (1, 1)
        CV_Assert(is_near(end_left.second, cv::Point2d(1.0, 1.0)));

        const auto end_right = calc_perpendicular_line(a, b, PerpendicularBasePoint::EndPoint, PerpendicularDirection::Right, 1.0);
        print_result("horizontal EndPoint, Right, length=1", end_right);
        // horizontal EndPoint, Right, length=1: (1, 0) -> (1, -1)
        CV_Assert(is_near(end_right.second, cv::Point2d(1.0, -1.0)));

        const auto mid_left = calc_perpendicular_line(a, b, PerpendicularBasePoint::MidPoint, PerpendicularDirection::Left, 1.0);
        print_result("horizontal MidPoint, Left, length=1", mid_left);
        // horizontal MidPoint, Left, length=1: (0.5, 0) -> (0.5, 1)
        CV_Assert(is_near(mid_left.first, cv::Point2d(0.5, 0.0)));
        CV_Assert(is_near(mid_left.second, cv::Point2d(0.5, 1.0)));

        const auto mid_right = calc_perpendicular_line(a, b, PerpendicularBasePoint::MidPoint, PerpendicularDirection::Right, 1.0);
        print_result("horizontal MidPoint, Right, length=1", mid_right);
        // horizontal MidPoint, Right, length=1: (0.5, 0) -> (0.5, -1)
        CV_Assert(is_near(mid_right.first, cv::Point2d(0.5, 0.0)));
        CV_Assert(is_near(mid_right.second, cv::Point2d(0.5, -1.0)));

        const auto start_left_length_2 = calc_perpendicular_line(a, b, PerpendicularBasePoint::StartPoint, PerpendicularDirection::Left, 2.0);
        print_result("horizontal StartPoint, Left, length=2", start_left_length_2);
        // horizontal StartPoint, Left, length=2: (0, 0) -> (0, 2)
        CV_Assert(is_near(start_left_length_2.second, cv::Point2d(0.0, 2.0)));

        // Left/Right 与 cross 函数“左侧为正”的约定一致
        CV_Assert(cross(a, b, start_left.second) > 0.0);
        CV_Assert(cross(a, b, start_right.second) < 0.0);

        // ---------- 数值验证：45 度斜线段 ----------
        const cv::Point2d c(0.0, 0.0);
        const cv::Point2d d(1.0, 1.0);

        const auto diagonal_left = calc_perpendicular_line(c, d, PerpendicularBasePoint::StartPoint, PerpendicularDirection::Left, std::sqrt(2.0));
        print_result("diagonal StartPoint, Left, length=sqrt(2)", diagonal_left);
        // diagonal StartPoint, Left, length=sqrt(2): (0, 0) -> (-1, 1)
        CV_Assert(is_near(diagonal_left.second, cv::Point2d(-1.0, 1.0)));

        const auto diagonal_right = calc_perpendicular_line(c, d, PerpendicularBasePoint::EndPoint, PerpendicularDirection::Right, std::sqrt(2.0));
        print_result("diagonal EndPoint, Right, length=sqrt(2)", diagonal_right);
        // diagonal EndPoint, Right, length=sqrt(2): (1, 1) -> (2, 0)
        CV_Assert(is_near(diagonal_right.second, cv::Point2d(2.0, 0.0)));

        const auto diagonal_mid_left = calc_perpendicular_line(c, d, PerpendicularBasePoint::MidPoint, PerpendicularDirection::Left, std::sqrt(2.0));
        print_result("diagonal MidPoint, Left, length=sqrt(2)", diagonal_mid_left);
        // diagonal MidPoint, Left, length=sqrt(2): (0.5, 0.5) -> (-0.5, 1.5)
        CV_Assert(is_near(diagonal_mid_left.first, cv::Point2d(0.5, 0.5)));
        CV_Assert(is_near(diagonal_mid_left.second, cv::Point2d(-0.5, 1.5)));

        // 垂直性：垂线向量与线段向量的点积为 0
        const double dot_product = (d.x - c.x) * (diagonal_left.second.x - diagonal_left.first.x) +
                                   (d.y - c.y) * (diagonal_left.second.y - diagonal_left.first.y);
        CV_Assert(std::abs(dot_product) < 1e-9);

        // 长度正确性
        CV_Assert(std::abs(calc_point_distance(diagonal_left.first, diagonal_left.second) - std::sqrt(2.0)) < 1e-9);

        // ---------- 数值验证：负长度等价于方向取反 ----------
        const auto negative_length = calc_perpendicular_line(a, b, PerpendicularBasePoint::StartPoint, PerpendicularDirection::Left, -1.0);
        print_result("horizontal StartPoint, Left, length=-1", negative_length);
        // horizontal StartPoint, Left, length=-1: (0, 0) -> (0, -1)
        CV_Assert(is_near(negative_length.second, cv::Point2d(0.0, -1.0)));

        // ---------- 数值验证：退化线段（两个端点重合），垂线方向无定义 ----------
        const auto degenerate = calc_perpendicular_line(c, c, PerpendicularBasePoint::EndPoint, PerpendicularDirection::Right, 5.0);
        print_result("degenerate EndPoint, Right, length=5", degenerate);
        // degenerate EndPoint, Right, length=5: (0, 0) -> (0, 0)
        CV_Assert(is_near(degenerate.first, c) && is_near(degenerate.second, c));

        std::cout << "Numeric checks passed." << std::endl;

        // ---------- 可视化：画出 6 种组合（起点/中点/终点 x 左侧/右侧） ----------
        cv::Mat test_img(700, 1200, CV_8UC3, cv::Scalar(30, 30, 30));
        const double draw_length = 150.0;

        const auto draw_perpendicular_examples = [&test_img](
                                                     const cv::Point2d &segment_start,
                                                     const cv::Point2d &segment_end,
                                                     const double length,
                                                     const std::string &title)
        {
            const std::vector<std::pair<PerpendicularBasePoint, PerpendicularDirection>> modes = {
                {PerpendicularBasePoint::StartPoint, PerpendicularDirection::Left},
                {PerpendicularBasePoint::StartPoint, PerpendicularDirection::Right},
                {PerpendicularBasePoint::MidPoint, PerpendicularDirection::Left},
                {PerpendicularBasePoint::MidPoint, PerpendicularDirection::Right},
                {PerpendicularBasePoint::EndPoint, PerpendicularDirection::Left},
                {PerpendicularBasePoint::EndPoint, PerpendicularDirection::Right}};
            const std::vector<cv::Scalar> colors = {
                cv::Scalar(0, 215, 255),
                cv::Scalar(0, 255, 0),
                cv::Scalar(255, 180, 0),
                cv::Scalar(255, 0, 255),
                cv::Scalar(0, 165, 255),
                cv::Scalar(180, 105, 255)};
            const std::vector<std::string> mode_names = {"start+Left", "start+Right", "mid+Left", "mid+Right", "end+Left", "end+Right"};

            // 原线段及其起点、中点、终点
            cv::line(test_img, segment_start, segment_end, cv::Scalar(220, 220, 220), 3, cv::LINE_AA);
            cv::circle(test_img, segment_start, 6, cv::Scalar(0, 0, 255), cv::FILLED, cv::LINE_AA);
            cv::putText(test_img, "start", segment_start + cv::Point2d(-70, 20), cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(0, 0, 255), 1, cv::LINE_AA);
            const cv::Point2d mid_point(
                (segment_start.x + segment_end.x) * 0.5,
                (segment_start.y + segment_end.y) * 0.5);
            cv::circle(test_img, mid_point, 6, cv::Scalar(0, 255, 255), cv::FILLED, cv::LINE_AA);
            cv::putText(test_img, "mid", mid_point + cv::Point2d(-20, -12), cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(0, 255, 255), 1, cv::LINE_AA);
            cv::circle(test_img, segment_end, 6, cv::Scalar(255, 0, 0), cv::FILLED, cv::LINE_AA);
            cv::putText(test_img, "end", segment_end + cv::Point2d(10, 20), cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(255, 0, 0), 1, cv::LINE_AA);

            for (size_t i = 0; i < modes.size(); ++i)
            {
                const auto perpendicular = calc_perpendicular_line(segment_start, segment_end, modes[i].first, modes[i].second, length);

                cv::arrowedLine(test_img, perpendicular.first, perpendicular.second, colors[i], 2, cv::LINE_AA, 0, 0.08);
                cv::putText(test_img, mode_names[i], perpendicular.second + cv::Point2d(8, -8), cv::FONT_HERSHEY_SIMPLEX, 0.55, colors[i], 1, cv::LINE_AA);
            }

            cv::putText(test_img, title, cv::Point(segment_start.x - 100, 55), cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(255, 255, 255), 2, cv::LINE_AA);
        };

        draw_perpendicular_examples(cv::Point2d(120.0, 380.0), cv::Point2d(480.0, 380.0), draw_length, "Horizontal segment");
        draw_perpendicular_examples(cv::Point2d(680.0, 230.0), cv::Point2d(1020.0, 570.0), draw_length * 0.87, "Diagonal segment");

        cv::imwrite("test_calc_perpendicular_line.jpg", test_img);
        std::cout << "Saved test_calc_perpendicular_line.jpg" << std::endl;

        if (show_windows)
        {
            cv::imshow("test_calc_perpendicular_line", test_img);
            cv::waitKey(0);
        }

        std::cout << "===================== test_calc_perpendicular_line =====================" << std::endl
                  << std::endl;
    }
}

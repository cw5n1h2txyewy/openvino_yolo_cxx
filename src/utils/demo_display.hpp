#pragma once

#include <opencv2/core.hpp>
#if !defined(YOLO_DEMO_HEADLESS)
#include <opencv2/highgui.hpp>
#endif

namespace demo
{
#if defined(YOLO_DEMO_HEADLESS)
    inline constexpr bool gui_available = false;
#else
    inline constexpr bool gui_available = true;
#endif

    /// 显示静态图像并等待按键，允许无 GUI 构建直接跳过。
    inline void show_image([[maybe_unused]] const char *title,
                           [[maybe_unused]] const cv::Mat &image,
                           [[maybe_unused]] bool show_windows)
    {
#if !defined(YOLO_DEMO_HEADLESS)
        if (show_windows)
        {
            cv::imshow(title, image);
            cv::waitKey(0);
        }
#endif
    }

    /// 显示视频帧，返回是否按 Esc 结束本段视频。
    inline bool show_video_frame([[maybe_unused]] const char *title,
                                 [[maybe_unused]] const cv::Mat &image,
                                 [[maybe_unused]] bool show_windows)
    {
#if !defined(YOLO_DEMO_HEADLESS)
        if (show_windows)
        {
            cv::imshow(title, image);
            return cv::waitKey(1) == 27;
        }
#endif
        return false;
    }

    inline void close_windows([[maybe_unused]] bool show_windows)
    {
#if !defined(YOLO_DEMO_HEADLESS)
        if (show_windows)
        {
            cv::destroyAllWindows();
        }
#endif
    }
}

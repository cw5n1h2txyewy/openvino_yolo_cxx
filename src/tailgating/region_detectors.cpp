#include "tailgating/region_detectors.hpp"

#include <algorithm>
#include <type_traits>
#include <utility>

namespace tailgating
{
    RegionDetectors::RegionDetectors(
        const RegionConfigs &configs,
        std::ostream *const log)
    {
        for (const auto &[id, config] : configs)
        {
            if (const auto *roi = std::get_if<RoiOccupancyConfig>(&config))
            {
                this->detectors_.try_emplace(id, std::in_place_type<RoiOccupancy>, *roi, log, id);
            }
            else
            {
                this->detectors_.try_emplace(id, std::in_place_type<PassageTiming>,
                                             std::get<PassageTimingConfig>(config), log, id);
            }
        }
    }

    std::string_view RegionDetectors::output_suffix() const
    {
        if (this->detectors_.empty())
        {
            return "";
        }
        if (std::all_of(this->detectors_.cbegin(), this->detectors_.cend(), [](const auto &region) {
                return std::holds_alternative<PassageTiming>(region.second);
            }))
        {
            return "--passage_timing";
        }
        return "--tailgating";
    }

    RegionResults RegionDetectors::detect(
        const cv::Size image_size,
        const std::vector<Global::YoloDetectBox> &boxes,
        const int frame_number)
    {
        RegionResults results;
        for (auto &[id, detector] : this->detectors_)
        {
            if (auto *occupancy = std::get_if<RoiOccupancy>(&detector))
            {
                auto result = frame_number == 0 ? occupancy->detect_image(image_size, boxes)
                                                : occupancy->detect_video_frame(image_size, boxes, frame_number);
                if (result)
                {
                    results.emplace(id, std::move(*result));
                }
            }
        }
        return results;
    }

    RegionResults RegionDetectors::detect_tracked_frame(
        const cv::Size image_size,
        const std::vector<Global::YoloDetectBox> &track_boxes,
        const int frame_number,
        const double timestamp_seconds)
    {
        RegionResults results;
        for (auto &[id, detector] : this->detectors_)
        {
            std::visit([&](auto &region) {
                if (auto result = region.detect_tracked_frame(image_size, track_boxes, frame_number, timestamp_seconds))
                {
                    results.emplace(id, std::move(*result));
                }
            }, detector);
        }
        return results;
    }

    void RegionDetectors::draw(
        cv::Mat &frame,
        const RegionResults &results) const
    {
        constexpr int label_spacing = 32;
        int label_y = 0;
        for (const auto &[id, result] : results)
        {
            const auto &detector = this->detectors_.at(id);
            std::visit([&](const auto &region) {
                using Result = typename std::decay_t<decltype(region)>::Result;
                region.draw_occupancy(frame, std::get<Result>(result), label_y);
            }, detector);
            label_y += label_spacing;
        }
    }
}

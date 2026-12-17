#include "tailgating/region_detectors.hpp"

#include <algorithm>
#include <ostream>
#include <utility>

namespace tailgating
{
    RegionDetectors::RegionDetectors(const RegionConfigs &configs, std::ostream *log) : log_(log)
    {
        for (const auto &[id, config] : configs)
        {
            if (const auto *roi = std::get_if<RoiOccupancyConfig>(&config))
            {
                this->detectors_.try_emplace(id, std::in_place_type<RoiOccupancy>, roi->roi, log, roi->anchor, id);
            }
            else
            {
                this->detectors_.try_emplace(id, std::in_place_type<PassageTiming>,
                                             std::get<PassageTimingConfig>(config));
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
        cv::Size image_size, const std::vector<Global::YoloDetectBox> &boxes, int frame_number)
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
        cv::Size image_size, const std::vector<Global::YoloDetectBox> &track_boxes, int frame_number,
        double timestamp_seconds)
    {
        RegionResults results;
        for (auto &[id, detector] : this->detectors_)
        {
            if (auto *occupancy = std::get_if<RoiOccupancy>(&detector))
            {
                if (auto result = occupancy->detect_tracked_frame(image_size, track_boxes, frame_number))
                {
                    results.emplace(id, std::move(*result));
                }
            }
            else
            {
                auto result = std::get<PassageTiming>(detector).detect_tracked_frame(
                    image_size, track_boxes, timestamp_seconds);
                if (this->log_)
                {
                    for (const auto &candidate : result.candidates)
                    {
                        *this->log_ << '[' << id << "] Frame " << frame_number
                                    << ", tailgating: CANDIDATE, track IDs: ["
                                    << candidate.previous_track_id << ", " << candidate.current_track_id << "]";
                        for (const auto &match : candidate.matches)
                        {
                            *this->log_ << ", " << match.rule_name << ": " << match.interval_seconds() << " s";
                        }
                        *this->log_ << '\n';
                    }
                }
                results.emplace(id, std::move(result));
            }
        }
        return results;
    }

    void RegionDetectors::draw(cv::Mat &frame, const RegionResults &results) const
    {
        constexpr int label_spacing = 32;
        int label_y = 0;
        for (const auto &[id, result] : results)
        {
            const auto &detector = this->detectors_.at(id);
            if (const auto *occupancy = std::get_if<OccupancyResult>(&result))
            {
                std::get<RoiOccupancy>(detector).draw_occupancy(frame, *occupancy, label_y);
            }
            else
            {
                std::get<PassageTiming>(detector).draw_occupancy(frame, std::get<PassageTimingResult>(result), id, label_y);
            }
            label_y += label_spacing;
        }
    }
}

#ifndef STRACK_H
#define STRACK_H
#pragma once

#include <opencv2/opencv.hpp>
#include "kalmanFilter.h"

namespace ByteTrack
{

    enum TrackState
    {
        New = 0,
        Tracked,
        Lost,
        Removed
    };

    class STrack
    {
    public:
        STrack(std::vector<float> initial_tlwh, float score, int class_id, int target_id);
        ~STrack();

        std::vector<float> static tlbr_to_tlwh(std::vector<float> &tlbr);
        void static multi_predict(std::vector<STrack *> &stracks, byte_kalman::KalmanFilter &kalman_filter);
        void static_tlwh();
        void static_tlbr();
        std::vector<float> tlwh_to_xywh(std::vector<float> tlwh_tmp);
        std::vector<float> to_xywh();
        void mark_lost();
        void mark_removed();
        std::uint64_t next_id();
        int end_frame();

        void activate(byte_kalman::KalmanFilter &kalman_filter, int frame_id);
        void re_activate(STrack &new_track, int frame_id, bool new_id = false);
        void update(STrack &new_track, int frame_id, int min_hits);
        cv::Scalar get_color() const;

    public:
        bool is_activated_;
        std::uint64_t track_id_;
        int state_;

        std::vector<float> initial_tlwh_;
        std::vector<float> tlwh_;
        std::vector<float> tlbr_;
        int frame_id_;
        int tracklet_len_;
        int start_frame_;

        KAL_MEAN mean_;
        KAL_COVA covariance_;
        float score_;
        int class_id_;
        int target_id_;

    private:
        int hits_ = 0; // 记录该目标累积匹配成功的次数
        byte_kalman::KalmanFilter kalman_filter_;
    };

}

#endif // STRACK_H

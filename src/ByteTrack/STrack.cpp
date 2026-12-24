#include "STrack.h"
#include <atomic>
#include <utility>

namespace ByteTrack
{

    STrack::STrack(std::vector<float> initial_tlwh, float score, int class_id, int target_id)
        : is_activated_(false),
          track_id_(0),
          state_(TrackState::New),
          initial_tlwh_(std::move(initial_tlwh)),
          tlwh_(4),
          tlbr_(4),
          frame_id_(0),
          tracklet_len_(0),
          start_frame_(0),
          score_(score),
          class_id_(class_id),
          target_id_(target_id)
    {
        static_tlwh();
        static_tlbr();
    }

    STrack::~STrack()
    {
    }

    void STrack::activate(byte_kalman::KalmanFilter &kalman_filter, int frame_id)
    {
        kalman_filter_ = kalman_filter;
        // 【解决id增长过快修改点】：延迟分配 id
        // track_id_ = next_id();

        std::vector<float> _tlwh_tmp(4);
        _tlwh_tmp[0] = initial_tlwh_[0];
        _tlwh_tmp[1] = initial_tlwh_[1];
        _tlwh_tmp[2] = initial_tlwh_[2];
        _tlwh_tmp[3] = initial_tlwh_[3];
        std::vector<float> xywh = tlwh_to_xywh(_tlwh_tmp);
        DETECTBOX xywh_box;
        xywh_box[0] = xywh[0];
        xywh_box[1] = xywh[1];
        xywh_box[2] = xywh[2];
        xywh_box[3] = xywh[3];
        auto mc = kalman_filter_.initiate(xywh_box);
        mean_ = mc.first;
        covariance_ = mc.second;

        static_tlwh();
        static_tlbr();

        tracklet_len_ = 0;
        state_ = TrackState::Tracked;

        hits_ = 1;            // 初始命中次数为 1
        track_id_ = 0;         // 此时还不分配 ID
        is_activated_ = false; // 默认不激活

        // 【解决id增长过快修改点】：判断是否为第一帧
        // if (frame_id == 1)
        // {
        //     is_activated_ = true;
        // }
        // if (frame_id == 1)
        // {
        //     is_activated_ = true;
        //     track_id_ = next_id(); // 只有第一帧的框直接转正，发身份证
        // }
        // else
        // {
        //     is_activated_ = false; // 其他帧的新框，进入考察期
        //     track_id_ = 0;         // 分配一个无效的占位 ID
        // }

        frame_id_ = frame_id;
        start_frame_ = frame_id;
    }

    void STrack::re_activate(STrack &new_track, int frame_id, bool new_id)
    {
        std::vector<float> xywh = tlwh_to_xywh(new_track.tlwh_);
        DETECTBOX xywh_box;
        xywh_box[0] = xywh[0];
        xywh_box[1] = xywh[1];
        xywh_box[2] = xywh[2];
        xywh_box[3] = xywh[3];
        auto mc = kalman_filter_.update(mean_, covariance_, xywh_box);
        mean_ = mc.first;
        covariance_ = mc.second;

        static_tlwh();
        static_tlbr();

        tracklet_len_ = 0;
        state_ = TrackState::Tracked;
        is_activated_ = true;
        frame_id_ = frame_id;
        score_ = new_track.score_;
        // 继承最新一帧对应的检测框索引
        target_id_ = new_track.target_id_;

        if (new_id)
            track_id_ = next_id();
    }

    void STrack::update(STrack &new_track, int frame_id, int min_hits)
    {
        frame_id_ = frame_id;
        tracklet_len_++;
        hits_++; // 每匹配到一次，计数加 1

        std::vector<float> xywh = tlwh_to_xywh(new_track.tlwh_);
        DETECTBOX xywh_box;
        xywh_box[0] = xywh[0];
        xywh_box[1] = xywh[1];
        xywh_box[2] = xywh[2];
        xywh_box[3] = xywh[3];

        auto mc = kalman_filter_.update(mean_, covariance_, xywh_box);
        mean_ = mc.first;
        covariance_ = mc.second;

        static_tlwh();
        static_tlbr();

        state_ = TrackState::Tracked;

        // 【解决id增长过快修改点】：如果是从“未激活”状态变为“激活”状态，此时才分配全局唯一 ID
        // is_activated_ = true;
        // 只有达到命中阈值，才分配 ID 并激活
        if (!is_activated_ && hits_ >= min_hits)
        {
            track_id_ = next_id(); // 考察期通过，正式发身份证
            is_activated_ = true;
        }

        score_ = new_track.score_;
        // 继承最新一帧对应的检测框索引
        target_id_ = new_track.target_id_;
    }

    void STrack::static_tlwh()
    {
        if (state_ == TrackState::New)
        {
            tlwh_[0] = initial_tlwh_[0];
            tlwh_[1] = initial_tlwh_[1];
            tlwh_[2] = initial_tlwh_[2];
            tlwh_[3] = initial_tlwh_[3];
            return;
        }

        tlwh_[0] = mean_[0];
        tlwh_[1] = mean_[1];
        tlwh_[2] = mean_[2];
        tlwh_[3] = mean_[3];

        // 上面直接使用 width, 这里不用再还原
        // tlwh_[2] *= tlwh_[3];
        tlwh_[0] -= tlwh_[2] / 2;
        tlwh_[1] -= tlwh_[3] / 2;
    }

    void STrack::static_tlbr()
    {
        tlbr_.clear();
        tlbr_.assign(tlwh_.begin(), tlwh_.end());
        tlbr_[2] += tlbr_[0];
        tlbr_[3] += tlbr_[1];
    }

    std::vector<float> STrack::tlwh_to_xywh(std::vector<float> tlwh_tmp)
    {
        std::vector<float> tlwh_output = tlwh_tmp;
        tlwh_output[0] += tlwh_output[2] / 2; // x_center
        tlwh_output[1] += tlwh_output[3] / 2; // y_center
        // tlwh_output[2] /= tlwh_output[3];  // 宽高比
        return tlwh_output;
    }

    std::vector<float> STrack::to_xywh()
    {
        return tlwh_to_xywh(tlwh_);
    }

    std::vector<float> STrack::tlbr_to_tlwh(std::vector<float> &tlbr)
    {
        std::vector<float> tlwh = tlbr;
        tlwh[2] -= tlwh[0];
        tlwh[3] -= tlwh[1];
        return tlwh;
    }

    void STrack::mark_lost()
    {
        state_ = TrackState::Lost;
    }

    void STrack::mark_removed()
    {
        state_ = TrackState::Removed;
    }

    std::uint64_t STrack::next_id()
    {
        static std::atomic<std::uint64_t> count{1};
        return count.fetch_add(1, std::memory_order_relaxed) + 1;
    }

    int STrack::end_frame()
    {
        return frame_id_;
    }

    void STrack::multi_predict(std::vector<STrack *> &stracks, byte_kalman::KalmanFilter &kalman_filter)
    {
        for (int i = 0; i < stracks.size(); i++)
        {
            if (stracks[i]->state_ != TrackState::Tracked)
            {
                stracks[i]->mean_[7] = 0;
            }
            kalman_filter.predict(stracks[i]->mean_, stracks[i]->covariance_);
            stracks[i]->static_tlwh();
            stracks[i]->static_tlbr();
        }
    }

    cv::Scalar STrack::get_color() const
    {
        int idx = track_id_ + 3;
        return cv::Scalar(37 * idx % 255, 17 * idx % 255, 29 * idx % 255);
    }

}

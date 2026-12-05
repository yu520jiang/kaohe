#pragma once
#include <opencv2/core.hpp>

#include <string>
#include <vector>

#include "algorithm/color_segmenter.h"
#include "algorithm/contour_extractor.h"
#include "config/detection_config.h"
#include "model/detection_types.h"

namespace redblue {

struct RunOptions {
    std::string input_path;
    std::string output_dir;
};
// 运行结束后用于终端汇总和 run_summary.txt 的统计信息。
struct RunSummary {
    int expected_frames = 0;
    int frames_read = 0;
    int red_frames = 0;
    int blue_frames = 0;
    int frames_without_any = 0;
    int total_red_boxes = 0;
    int total_blue_boxes = 0;
    int max_red_boxes = 0;
    int max_blue_boxes = 0;
    double elapsed_seconds = 0.0;

    std::vector<int> red_missing_frames;
    std::vector<int> blue_missing_frames;

    std::string video_path;
    std::string red_mask_path;
    std::string blue_mask_path;
    std::string keyframe_result_path;
    std::string summary_path;
    std::string keyframe_dir;
};
// 视频处理流水线：打开视频 -> 逐帧分割/轮廓/绘制 -> 写出完整视频与样例文件。
class VideoAnnotator {
public:
    VideoAnnotator(DetectionConfig config, RunOptions options);

    // 成功返回 true；失败时 error 中包含可直接展示给用户的原因。
    bool run(RunSummary& summary, std::string& error);

private:
    FrameDetection detect(const cv::Mat& frame) const;
    void drawDetection(cv::Mat& canvas, const FrameDetection& detection) const;
    void drawHud(cv::Mat& canvas, int frame_index, int frame_count, std::size_t red_count,
                 std::size_t blue_count) const;

    DetectionConfig config_;
    RunOptions options_;
    ColorSegmenter segmenter_;
    ContourExtractor extractor_;
};

}  // namespace redblue

#pragma once
#include <sstream>
#include <string>
#include <vector>

#include "model/detection_types.h"

namespace redblue {

// 所有可调参数集中在此处，便于复现实验和写报告。
struct DetectionConfig {
    ColorSpec red;
    ColorSpec blue;

    // 原始像素面积5000 px 
    // 用于滤掉反光、压缩噪点和远处同色小物件。
    double min_contour_area = 5000.0;

    // 形态学去噪：先开运算去掉孤立噪点，再闭运算填补高光造成的小孔。
    int open_kernel_size = 5;
    int close_kernel_size = 7;

    // 同一方块被棱线/贴纸切成多个轮廓时，若外接矩形间距不超过该值则合并。
    int merge_gap_px = 12;

    // 抽样帧：75% 
    int sample_percent = 75;
    //========================================
    //关键帧抽查
    std::vector<int> keyframe_percents{};
    //========================================
    // 终端进度输出帧。
    int progress_every = 30;

    static DetectionConfig defaults() {
        DetectionConfig config;

        // S>=120 可排除木地板和白色贴纸（S<60）；
        // V>=45 保留阴影面，同时排除接近黑色的像素。
        config.red.label = "RED";
        config.red.box_color = cv::Scalar(0, 0, 255);
        config.red.segments = {
            {0, 10, 120, 45},
            {170, 180, 120, 45},
        };

        // 蓝色方块 H 集中在 108~122。下限取 110 可排除浅蓝色篷布、
        // S>=120 排除白字和灰白地面。
        config.blue.label = "BLUE";
        config.blue.box_color = cv::Scalar(255, 0, 0);
        config.blue.segments = {
            {110, 135, 120, 40},
        };

        return config;
    }

    std::string describe() const {
        std::ostringstream out;
        out << "红色 H" << hueText(red) << " S>=" << red.segments.front().saturation_min
            << " V>=" << red.segments.front().value_min;
        out << " | 蓝色 H" << hueText(blue) << " S>=" << blue.segments.front().saturation_min
            << " V>=" << blue.segments.front().value_min;
        out << " | 最小面积 " << static_cast<int>(min_contour_area) << " px";
        out << " | 开运算 " << open_kernel_size << "x" << open_kernel_size;
        out << " | 闭运算 " << close_kernel_size << "x" << close_kernel_size;
        out << " | 合并间距 " << merge_gap_px << " px";
        return out.str();
    }

private:
    static std::string hueText(const ColorSpec& spec) {
        std::ostringstream out;
        for (std::size_t i = 0; i < spec.segments.size(); ++i) {
            if (i != 0) {
                out << " U ";
            }
            out << '[' << spec.segments[i].hue_low << ',' << spec.segments[i].hue_high << ']';
        }
        return out.str();
    }
};

inline constexpr char kResultVideoName[] = "red_blue_annotated.mp4";
inline constexpr char kRedMaskName[] = "red_mask_sample.png";
inline constexpr char kBlueMaskName[] = "blue_mask_sample.png";
inline constexpr char kKeyframeResultName[] = "keyframe_result.jpg";
inline constexpr char kSummaryName[] = "run_summary.txt";
inline constexpr char kKeyframeDirName[] = "keyframes";

}  // namespace redblue

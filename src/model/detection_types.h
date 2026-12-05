#pragma once
#include <opencv2/core.hpp>

#include <string>
#include <vector>

namespace redblue {

// 单个 HSV 色相区间；S/V 下限在同一颜色的多个区间之间共享。
struct HsvThreshold {
    int hue_low = 0;
    int hue_high = 0;
    int saturation_min = 0;
    int value_min = 0;
};

// 一类目标颜色用区间数组描述。
struct ColorSpec {
    std::string label;                 
    std::vector<HsvThreshold> segments; 
    cv::Scalar box_color;
};

// 一个保留下来的轮廓，或由相邻轮廓合并得到的目标区域。
struct TargetBox {
    cv::Rect rect;
    double contour_area = 0.0;
};

// 单帧检测结果（掩码用于样例输出，矩形用于绘制）。
struct FrameDetection {
    cv::Mat red_mask;
    cv::Mat blue_mask;
    std::vector<TargetBox> red_boxes;
    std::vector<TargetBox> blue_boxes;

    bool hasTarget() const { return !red_boxes.empty() || !blue_boxes.empty(); }
};

}  // namespace redblue

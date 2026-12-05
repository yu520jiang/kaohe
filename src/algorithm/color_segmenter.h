#pragma once
#include <opencv2/core.hpp>
#include "config/detection_config.h"

namespace redblue {
// BGR -> HSV，并按配置生成红色/蓝色二值掩码。
// 红色由两个色相区间分别 inRange 后用 bitwise_or 合并。
class ColorSegmenter {
public:
    explicit ColorSegmenter(DetectionConfig config);

    void buildMasks(const cv::Mat& bgr, cv::Mat& red_mask, cv::Mat& blue_mask) const;

private:
    cv::Mat maskForColor(const cv::Mat& hsv, const ColorSpec& spec) const;

    DetectionConfig config_;
};

}  // namespace redblue

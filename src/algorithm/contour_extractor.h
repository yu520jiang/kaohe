#pragma once
#include <opencv2/core.hpp>
#include <vector>
#include "config/detection_config.h"
#include "model/detection_types.h"

namespace redblue {

// 对单通道掩码做 findContours -> 面积过滤 -> 外接矩形 -> 相邻框合并。
class ContourExtractor {
public:
    explicit ContourExtractor(const DetectionConfig& config);

    std::vector<TargetBox> extract(const cv::Mat& mask) const;

private:
    std::vector<TargetBox> mergeNearbyBoxes(std::vector<TargetBox> boxes) const;

    DetectionConfig config_;
};

}  // namespace redblue

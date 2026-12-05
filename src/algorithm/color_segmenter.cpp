#include "algorithm/color_segmenter.h"
#include <opencv2/imgproc.hpp>

#include <stdexcept>
#include <utility>

namespace redblue {
ColorSegmenter::ColorSegmenter(DetectionConfig config) : config_(std::move(config)) {
    if (config_.red.segments.empty() || config_.blue.segments.empty()) {
        throw std::invalid_argument("颜色配置不能为空");
    }
}
// 生成红色和蓝色掩码；红色两段区间在 maskForColor 内合并。
void ColorSegmenter::buildMasks(const cv::Mat& bgr, cv::Mat& red_mask, cv::Mat& blue_mask) const {
    if (bgr.empty() || bgr.type() != CV_8UC3) {
        throw std::invalid_argument("输入帧必须是非空 8UC3 BGR 图像");
    }

    cv::Mat hsv;
    cv::cvtColor(bgr, hsv, cv::COLOR_BGR2HSV);

    red_mask = maskForColor(hsv, config_.red);
    blue_mask = maskForColor(hsv, config_.blue);
}

cv::Mat ColorSegmenter::maskForColor(const cv::Mat& hsv, const ColorSpec& spec) const {
    cv::Mat merged;
    for (const HsvThreshold& segment : spec.segments) {
        cv::Mat part;
        cv::inRange(hsv,
                    cv::Scalar(segment.hue_low, segment.saturation_min, segment.value_min),
                    cv::Scalar(segment.hue_high, 255, 255),
                    part);

        if (merged.empty()) {
            merged = part;
        } else {
            cv::bitwise_or(merged, part, merged);
        }
    }

    if (config_.open_kernel_size > 1) {
        const cv::Mat kernel = cv::getStructuringElement(
            cv::MORPH_ELLIPSE, cv::Size(config_.open_kernel_size, config_.open_kernel_size));
        cv::morphologyEx(merged, merged, cv::MORPH_OPEN, kernel);
    }
    if (config_.close_kernel_size > 1) {
        const cv::Mat kernel = cv::getStructuringElement(
            cv::MORPH_ELLIPSE, cv::Size(config_.close_kernel_size, config_.close_kernel_size));
        cv::morphologyEx(merged, merged, cv::MORPH_CLOSE, kernel);
    }
    return merged;
}

}  // namespace redblue

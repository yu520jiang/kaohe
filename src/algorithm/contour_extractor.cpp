#include "algorithm/contour_extractor.h"
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

namespace redblue {
namespace {
// 两个矩形在水平/垂直方向上最近距离不超过 gap 即视为同一目标的候选片段。
bool overlapsWithGap(const cv::Rect& a, const cv::Rect& b, int gap) {
    return a.x - gap < b.x + b.width &&
           b.x - gap < a.x + a.width &&
           a.y - gap < b.y + b.height &&
           b.y - gap < a.y + a.height;
}

cv::Rect unitedRect(const cv::Rect& a, const cv::Rect& b) {
    const int x1 = std::min(a.x, b.x);
    const int y1 = std::min(a.y, b.y);
    const int x2 = std::max(a.x + a.width, b.x + b.width);
    const int y2 = std::max(a.y + a.height, b.y + b.height);
    return cv::Rect(x1, y1, x2 - x1, y2 - y1);
}

}  // namespace

ContourExtractor::ContourExtractor(const DetectionConfig& config) : config_(config) {}

std::vector<TargetBox> ContourExtractor::extract(const cv::Mat& mask) const {
    if (mask.empty()) {
        return {};
    }

    // findContours 在旧版 OpenCV 中会改写输入，传入副本更稳妥。
    cv::Mat binary = mask.clone();
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(binary, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    std::vector<TargetBox> boxes;
    boxes.reserve(contours.size());
    for (const auto& contour : contours) {
        const double area = cv::contourArea(contour);
        if (area < config_.min_contour_area) {
            continue;
        }

        TargetBox box;
        box.rect = cv::boundingRect(contour);
        box.contour_area = area;
        if (box.rect.width > 0 && box.rect.height > 0) {
            boxes.push_back(box);
        }
    }

    boxes = mergeNearbyBoxes(std::move(boxes));
    std::sort(boxes.begin(), boxes.end(), [](const TargetBox& a, const TargetBox& b) {
        return a.rect.area() > b.rect.area();
    });
    return boxes;
}

// 合并距离过近的框，避免同一目标被棱线切成多个框。
std::vector<TargetBox> ContourExtractor::mergeNearbyBoxes(std::vector<TargetBox> boxes) const {
    bool changed = true;
    while (changed) {
        changed = false;
        for (std::size_t i = 0; i < boxes.size() && !changed; ++i) {
            for (std::size_t j = i + 1; j < boxes.size(); ++j) {
                if (!overlapsWithGap(boxes[i].rect, boxes[j].rect, config_.merge_gap_px)) {
                    continue;
                }
                boxes[i].rect = unitedRect(boxes[i].rect, boxes[j].rect);
                boxes[i].contour_area += boxes[j].contour_area;
                boxes.erase(boxes.begin() + static_cast<std::ptrdiff_t>(j));
                changed = true;
                break;
            }
        }
    }
    return boxes;
}

}  // namespace redblue

#include "app/video_annotator.h"

#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <utility>

#include "util/output_utils.h"

namespace redblue {
namespace {

// 用于终端提示和运行记录。
std::string frameRanges(const std::vector<int>& frames) {
    if (frames.empty()) {
        return "无";
    }

    std::ostringstream out;
    bool first_range = true;
    int range_start = frames.front();
    int range_end = range_start;

    auto flush = [&](int start, int end) {
        if (!first_range) {
            out << ", ";
        }
        out << start;
        if (end != start) {
            out << '-' << end;
        }
        first_range = false;
    };

    for (std::size_t i = 1; i < frames.size(); ++i) {
        if (frames[i] == range_end + 1) {
            range_end = frames[i];
        } else {
            flush(range_start, range_end);
            range_start = range_end = frames[i];
        }
    }
    flush(range_start, range_end);
    return out.str();
}

std::string keyframeName(int percent) {
    std::ostringstream out;
    out << "keyframe_" << std::setw(2) << std::setfill('0') << percent << ".jpg";
    return out.str();
}

int percentageFrame(int frame_count, int percent) {
    if (frame_count <= 1) {
        return 0;
    }
    return static_cast<int>(std::lround((frame_count - 1) * percent / 100.0));
}

}  // namespace

VideoAnnotator::VideoAnnotator(DetectionConfig config, RunOptions options)
    : config_(std::move(config)),
      options_(std::move(options)),
      segmenter_(config_),
      extractor_(config_) {}

FrameDetection VideoAnnotator::detect(const cv::Mat& frame) const {
    FrameDetection detection;
    segmenter_.buildMasks(frame, detection.red_mask, detection.blue_mask);
    detection.red_boxes = extractor_.extract(detection.red_mask);
    detection.blue_boxes = extractor_.extract(detection.blue_mask);
    return detection;
}

// 主流程：打开视频，逐帧检测、绘制、写出，并汇总统计。
bool VideoAnnotator::run(RunSummary& summary, std::string& error) {
    summary = RunSummary{};
    const auto started_at = std::chrono::steady_clock::now();

    cv::VideoCapture capture(options_.input_path);
    if (!capture.isOpened()) {
        error = "无法打开输入视频: " + options_.input_path +
                "（请检查路径、文件是否存在以及 OpenCV 的 FFmpeg 支持）";
        return false;
    }

    const double fps = capture.get(cv::CAP_PROP_FPS);
    const double frame_count_value = capture.get(cv::CAP_PROP_FRAME_COUNT);
    const int reported_frames =
        (std::isfinite(frame_count_value) && frame_count_value > 0.0)
            ? static_cast<int>(std::lround(frame_count_value))
            : 0;
    if (!(fps > 1e-3) || fps > 1000.0) {
        error = "输入视频帧率无效: " + std::to_string(fps);
        return false;
    }

    if (!ensureDirectory(options_.output_dir, error)) {
        return false;
    }

    const std::string keyframe_dir = joinPath(options_.output_dir, kKeyframeDirName);
    if (!ensureDirectory(keyframe_dir, error)) {
        return false;
    }

    summary.expected_frames = std::max(0, reported_frames);
    summary.keyframe_dir = keyframe_dir;
    summary.video_path = joinPath(options_.output_dir, kResultVideoName);
    summary.red_mask_path = joinPath(options_.output_dir, kRedMaskName);
    summary.blue_mask_path = joinPath(options_.output_dir, kBlueMaskName);
    summary.keyframe_result_path = joinPath(options_.output_dir, kKeyframeResultName);
    summary.summary_path = joinPath(options_.output_dir, kSummaryName);

    std::cout << "[INFO] 输入视频: " << options_.input_path << '\n';
    std::cout << "[INFO] 输出目录: " << options_.output_dir << '\n';
    std::cout << "[INFO] 视频帧率: " << std::fixed << std::setprecision(3) << fps << " fps\n";
    if (summary.expected_frames > 0) {
        std::cout << "[INFO] 视频帧数: " << summary.expected_frames << '\n';
    }
    std::cout << "[INFO] 检测参数: " << config_.describe() << '\n';
    std::cout << "[INFO] 输出视频: " << summary.video_path << '\n';
//关键帧
    std::vector<std::pair<int, int>> keyframes;
    if (summary.expected_frames > 0) {
        for (const int percent : config_.keyframe_percents) {
            if (percent < 0 || percent > 100) {
                continue;
            }
            keyframes.emplace_back(percentageFrame(summary.expected_frames, percent), percent);
        }
    }
    const int sample_frame = summary.expected_frames > 0
                                 ? percentageFrame(summary.expected_frames, config_.sample_percent)
                                 : 0;
                                 
    cv::VideoWriter writer;
    cv::Size output_size;
    bool writer_ready = false;

    cv::Mat frame;
    int frame_index = 0;
    std::cout << "[INFO] 开始逐帧处理...\n";

    while (capture.read(frame)) {
        if (frame.empty()) {
            break;
        }

        if (!writer_ready) {
            output_size = frame.size();
            writer.open(summary.video_path,
                        cv::VideoWriter::fourcc('m', 'p', '4', 'v'),
                        fps,
                        output_size);
            if (!writer.isOpened()) {
                error = "无法创建输出视频: " + summary.video_path +
                        "（请检查目录写权限和 OpenCV 的 mp4v 编码支持）";
                return false;
            }
            writer_ready = true;
        }

        if (frame.size() != output_size) {
            error = "输入视频帧尺寸发生变化，无法保持输出尺寸一致";
            return false;
        }

        const FrameDetection detection = detect(frame);

        ++summary.frames_read;
        const std::size_t red_count = detection.red_boxes.size();
        const std::size_t blue_count = detection.blue_boxes.size();

        summary.total_red_boxes += static_cast<int>(red_count);
        summary.total_blue_boxes += static_cast<int>(blue_count);
        summary.max_red_boxes = std::max(summary.max_red_boxes, static_cast<int>(red_count));
        summary.max_blue_boxes = std::max(summary.max_blue_boxes, static_cast<int>(blue_count));

        if (red_count > 0) {
            ++summary.red_frames;
        } else {
            summary.red_missing_frames.push_back(frame_index);
        }
        if (blue_count > 0) {
            ++summary.blue_frames;
        } else {
            summary.blue_missing_frames.push_back(frame_index);
        }
        if (!detection.hasTarget()) {
            ++summary.frames_without_any;
        }

        // 样例掩码在 sample_percent 指定的帧保存。
        if (frame_index == sample_frame) {
            std::string write_error;
            if (!writeImage(summary.red_mask_path, detection.red_mask, write_error)) {
                std::cerr << "[WARN] " << write_error << '\n';
            }
            if (!writeImage(summary.blue_mask_path, detection.blue_mask, write_error)) {
                std::cerr << "[WARN] " << write_error << '\n';
            }
        }

        cv::Mat annotated = frame.clone();
        drawDetection(annotated, detection);

        for (const auto& keyframe : keyframes) {
            if (keyframe.first != frame_index) {
                continue;
            }

            std::string write_error;
            const std::string keyframe_path =
                joinPath(keyframe_dir, keyframeName(keyframe.second));
            if (!writeImage(keyframe_path, annotated, write_error)) {
                std::cerr << "[WARN] " << write_error << '\n';
            }
        }

        if (frame_index == sample_frame) {
            std::string write_error;
            if (!writeImage(summary.keyframe_result_path, annotated, write_error)) {
                std::cerr << "[WARN] " << write_error << '\n';
            }
        }

        drawHud(annotated, frame_index, summary.expected_frames, red_count, blue_count);
        writer.write(annotated);

        const bool should_report =
            frame_index == 0 ||
            (frame_index + 1) % std::max(1, config_.progress_every) == 0 ||
            (summary.expected_frames > 0 && frame_index + 1 == summary.expected_frames);
        if (should_report) {
            std::cout << "[INFO] 处理 " << (frame_index + 1);
            if (summary.expected_frames > 0) {
                std::cout << '/' << summary.expected_frames;
            }
            std::cout << " 帧 | 红框 " << red_count << " | 蓝框 " << blue_count << '\n';
        }

        ++frame_index;
    }

    writer.release();
    if (summary.frames_read == 0) {
        error = "未能从输入视频读取任何帧: " + options_.input_path;
        return false;
    }

    if (summary.expected_frames > 0 && summary.frames_read != summary.expected_frames) {
        std::cout << "[WARN] 读取提前结束: 容器声明 " << summary.expected_frames
                  << " 帧，实际读取 " << summary.frames_read << " 帧\n";
    } else {
        std::cout << "[INFO] 读取结束: 共处理 " << summary.frames_read << " 帧\n";
    }

    if (summary.red_missing_frames.empty()) {
        std::cout << "[INFO] 红色目标: 所有帧均检测到\n";
    } else if (summary.red_frames == 0) {
        std::cout << "[WARN] 整个视频未检测到红色目标\n";
    } else {
        std::cout << "[WARN] 红色目标缺失 " << summary.red_missing_frames.size()
                  << " 帧: " << frameRanges(summary.red_missing_frames) << '\n';
    }

    if (summary.blue_missing_frames.empty()) {
        std::cout << "[INFO] 蓝色目标: 所有帧均检测到\n";
    } else if (summary.blue_frames == 0) {
        std::cout << "[WARN] 整个视频未检测到蓝色目标\n";
    } else {
        std::cout << "[WARN] 蓝色目标缺失 " << summary.blue_missing_frames.size()
                  << " 帧: " << frameRanges(summary.blue_missing_frames) << '\n';
    }

    if (summary.frames_without_any > 0) {
        std::cout << "[WARN] 有 " << summary.frames_without_any
                  << " 帧未检测到任何红/蓝目标，已输出原画面\n";
    }

    const auto finished_at = std::chrono::steady_clock::now();
    summary.elapsed_seconds =
        std::chrono::duration<double>(finished_at - started_at).count();

    std::ostringstream report;
    report << "红蓝目标视频检测 - 运行记录\n"
           << "========================================\n"
           << "输入视频: " << options_.input_path << '\n'
           << "输出视频: " << summary.video_path << '\n'
           << "帧率: " << std::fixed << std::setprecision(3) << fps << " fps\n"
           << "声明帧数: " << summary.expected_frames << '\n'
           << "实际处理帧数: " << summary.frames_read << '\n'
           << "耗时: " << std::fixed << std::setprecision(2) << summary.elapsed_seconds << " s\n\n"
           << "检测参数:\n  " << config_.describe() << "\n\n"
           << "检测统计:\n"
           << "  红色目标帧数: " << summary.red_frames << '\n'
           << "  蓝色目标帧数: " << summary.blue_frames << '\n'
           << "  红色目标总框数: " << summary.total_red_boxes << '\n'
           << "  蓝色目标总框数: " << summary.total_blue_boxes << '\n'
           << "  红色单帧最多框数: " << summary.max_red_boxes << '\n'
           << "  蓝色单帧最多框数: " << summary.max_blue_boxes << '\n'
           << "  无任何目标帧数: " << summary.frames_without_any << '\n'
           << "  红色缺失帧段: " << frameRanges(summary.red_missing_frames) << '\n'
           << "  蓝色缺失帧段: " << frameRanges(summary.blue_missing_frames) << "\n\n"
           << "输出文件:\n"
           << "  " << summary.video_path << '\n'
           << "  " << summary.red_mask_path << '\n'
           << "  " << summary.blue_mask_path << '\n'
           << "  " << summary.keyframe_result_path << '\n'
           << "  " << keyframe_dir << "/keyframe_XX.jpg\n";

    std::string write_error;
    if (!writeTextFile(summary.summary_path, report.str(), write_error)) {
        std::cerr << "[WARN] " << write_error << '\n';
    }

    std::cout << "[INFO] 统计: 红框 " << summary.total_red_boxes << " 个 / 蓝框 "
              << summary.total_blue_boxes << " 个 | 单帧最多 红 "
              << summary.max_red_boxes << " / 蓝 " << summary.max_blue_boxes << '\n';
    std::cout << "[INFO] 输出文件:\n"
              << "        " << summary.video_path << '\n'
              << "        " << summary.red_mask_path << '\n'
              << "        " << summary.blue_mask_path << '\n'
              << "        " << summary.keyframe_result_path << '\n'
              << "        " << summary.keyframe_dir << "/keyframe_05..95.jpg\n";
    std::cout << "[INFO] 运行记录: " << summary.summary_path << '\n';
    std::cout << "[INFO] 完成，用时 " << std::fixed << std::setprecision(2)
              << summary.elapsed_seconds << " s\n";
    return true;
}

void VideoAnnotator::drawDetection(cv::Mat& canvas, const FrameDetection& detection) const {
    const int thickness = std::max(2, static_cast<int>(std::lround(canvas.rows / 300.0)));
    const double scale = std::max(0.5, canvas.rows / 1080.0 * 0.9);
    const int font = cv::FONT_HERSHEY_SIMPLEX;

    const auto draw_boxes = [&](const std::vector<TargetBox>& boxes, const ColorSpec& spec) {
        for (const TargetBox& box : boxes) {
            cv::rectangle(canvas, box.rect, spec.box_color, thickness, cv::LINE_AA);

            int baseline = 0;
            const cv::Size text_size = cv::getTextSize(spec.label, font, scale, 2, &baseline);
            int x = std::max(0, box.rect.x);
            int y = box.rect.y - 8;
            if (y - text_size.height < 0) {
                y = box.rect.y + text_size.height + 8;
            }
            y = std::min(canvas.rows - 1, y);
            x = std::min(std::max(0, canvas.cols - text_size.width - 2), x);

            // 先描黑边再写字，保证红字/蓝字在复杂背景上可读。
            cv::putText(canvas, spec.label, cv::Point(x + 1, y + 1), font, scale,
                        cv::Scalar(0, 0, 0), 3, cv::LINE_AA);
            cv::putText(canvas, spec.label, cv::Point(x, y), font, scale, spec.box_color, 2,
                        cv::LINE_AA);
        }
    };

    draw_boxes(detection.red_boxes, config_.red);
    draw_boxes(detection.blue_boxes, config_.blue);
}

void VideoAnnotator::drawHud(cv::Mat& canvas, int frame_index, int frame_count,
                             std::size_t red_count, std::size_t blue_count) const {
    std::ostringstream text;
    text << "Frame " << std::setw(3) << std::setfill('0') << (frame_index + 1);
    if (frame_count > 0) {
        text << '/' << frame_count;
    }
    text << "   RED " << red_count << "   BLUE " << blue_count;

    const std::string label = text.str();
    const int font = cv::FONT_HERSHEY_SIMPLEX;
    const double scale = std::max(0.5, canvas.rows / 1080.0 * 0.7);
    int baseline = 0;
    const cv::Size text_size = cv::getTextSize(label, font, scale, 2, &baseline);
    const int padding = 10;
    const int bar_width = std::min(canvas.cols, text_size.width + 2 * padding);
    const int bar_height =
        std::min(canvas.rows, text_size.height + baseline + 2 * padding);

    const cv::Rect bar(0, 0, bar_width, bar_height);
    cv::Mat roi = canvas(bar);
    const cv::Mat shade(roi.size(), roi.type(), cv::Scalar(0, 0, 0));
    cv::addWeighted(roi, 0.55, shade, 0.45, 0.0, roi);

    cv::putText(canvas, label, cv::Point(padding, padding + text_size.height), font, scale,
                cv::Scalar(255, 255, 255), 2, cv::LINE_AA);
}

}  // namespace redblue

#include "app/color_mask_demo.h"

#include <iostream>
#include <string>
#include <utility>

#include "app/video_annotator.h"
#include "config/detection_config.h"

int runColorMaskDemo(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "用法: " << argv[0] << " <输入视频> <输出目录>\n"
                  << "示例: " << argv[0]
                  << " input/final_assessment_red_blue.mp4 result\n";
        return 2;
    }

    redblue::DetectionConfig config = redblue::DetectionConfig::defaults();
    redblue::RunOptions options;
    options.input_path = argv[1];
    options.output_dir = argv[2];

    redblue::VideoAnnotator annotator(std::move(config), std::move(options));
    redblue::RunSummary summary;
    std::string error;
    if (!annotator.run(summary, error)) {
        std::cerr << "[ERROR] " << error << '\n';
        return 1;
    }
    return 0;
}

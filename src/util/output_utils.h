#pragma once
#include <opencv2/core.hpp>

#include <string>

namespace redblue {

// 创建目录
bool ensureDirectory(const std::string& path, std::string& error);

std::string joinPath(const std::string& directory, const std::string& name);

bool writeImage(const std::string& path, const cv::Mat& image, std::string& error);

bool writeTextFile(const std::string& path, const std::string& text, std::string& error);

}  // namespace redblue

// 目录创建、路径拼接、图片/文本保存工具。
#include "util/output_utils.h"
#include <opencv2/imgcodecs.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <vector>

namespace redblue {
namespace {

std::string lowerExtension(const std::filesystem::path& path) {
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

}  // namespace

bool ensureDirectory(const std::string& path, std::string& error) {
    std::error_code ec;
    const std::filesystem::path dir(path);
    if (std::filesystem::exists(dir, ec)) {
        if (ec || !std::filesystem::is_directory(dir, ec)) {
            error = "输出路径已存在但不是目录: " + path;
            return false;
        }
        return true;
    }

    std::filesystem::create_directories(dir, ec);
    if (ec) {
        error = "无法创建目录 '" + path + "': " + ec.message();
        return false;
    }
    return true;
}

std::string joinPath(const std::string& directory, const std::string& name) {
    return (std::filesystem::path(directory) / name).string();
}

bool writeImage(const std::string& path, const cv::Mat& image, std::string& error) {
    if (image.empty()) {
        error = "待保存图像为空: " + path;
        return false;
    }

    const std::filesystem::path target(path);
    const std::string extension = lowerExtension(target);
    if (extension != ".png" && extension != ".jpg" && extension != ".jpeg") {
        error = "不支持的图像扩展名: " + path;
        return false;
    }

    std::vector<unsigned char> buffer;
    const std::vector<int> params =
        (extension == ".jpg" || extension == ".jpeg") ? std::vector<int>{cv::IMWRITE_JPEG_QUALITY, 95}
                                                       : std::vector<int>{};
    if (!cv::imencode(extension, image, buffer, params)) {
        error = "图像编码失败: " + path;
        return false;
    }

    std::error_code ec;
    if (!target.parent_path().empty()) {
        std::filesystem::create_directories(target.parent_path(), ec);
        if (ec) {
            error = "无法创建图像目录 '" + target.parent_path().string() + "': " + ec.message();
            return false;
        }
    }

    std::ofstream output(target, std::ios::binary);
    if (!output) {
        error = "无法写入文件: " + path;
        return false;
    }
    output.write(reinterpret_cast<const char*>(buffer.data()),
                 static_cast<std::streamsize>(buffer.size()));
    if (!output) {
        error = "写入文件失败: " + path;
        return false;
    }
    return true;
}

bool writeTextFile(const std::string& path, const std::string& text, std::string& error) {
    const std::filesystem::path target(path);
    std::error_code ec;
    if (!target.parent_path().empty()) {
        std::filesystem::create_directories(target.parent_path(), ec);
        if (ec) {
            error = "无法创建文本目录 '" + target.parent_path().string() + "': " + ec.message();
            return false;
        }
    }

    std::ofstream output(target, std::ios::binary);
    if (!output) {
        error = "无法写入文件: " + path;
        return false;
    }
    output << text;
    if (!output) {
        error = "写入文件失败: " + path;
        return false;
    }
    return true;
}

}  // namespace redblue

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace myc {

// 源码中的位置：文件 id + 字节偏移，行列由 SourceManager 计算
struct SourceLocation {
    uint32_t fileId = 0;
    uint32_t offset = 0;

    bool isValid() const { return fileId != 0 || offset != 0; }
};

// 计算后的行列位置（用于诊断输出）
struct LineColumn {
    uint32_t line = 1;
    uint32_t column = 1;
};

class SourceManager {
public:
    // 注册一个源文件，返回 fileId（从 1 开始，0 保留给"无效"）
    uint32_t addFile(std::string path, std::string content);

    const std::string& getContent(uint32_t fileId) const;
    const std::string& getPath(uint32_t fileId) const;

    // 把 SourceLocation 映射成行列
    LineColumn getLineColumn(SourceLocation loc) const;

private:
    struct File {
        std::string path;
        std::string content;
    };
    std::vector<File> files_;  // files_[0] 是占位，真实文件从下标 1 开始
};

} // namespace myc
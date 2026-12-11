#include "support/source_manager.h"

#include <cassert>

namespace myc {

uint32_t SourceManager::addFile(std::string path, std::string content) {
    // 第一次调用时插入占位，保证 fileId 从 1 开始
    if (files_.empty()) {
        files_.push_back(File{"<invalid>", ""});
    }
    files_.push_back(File{std::move(path), std::move(content)});
    return static_cast<uint32_t>(files_.size() - 1);
}

const std::string& SourceManager::getContent(uint32_t fileId) const {
    assert(fileId < files_.size());
    return files_[fileId].content;
}

const std::string& SourceManager::getPath(uint32_t fileId) const {
    assert(fileId < files_.size());
    return files_[fileId].path;
}

LineColumn SourceManager::getLineColumn(SourceLocation loc) const {
    LineColumn result;
    if (loc.fileId >= files_.size()) {
        return result;
    }
    const std::string& content = files_[loc.fileId].content;
    uint32_t line = 1, col = 1;
    uint32_t limit = loc.offset < content.size() ? loc.offset
                                                 : static_cast<uint32_t>(content.size());
    for (uint32_t i = 0; i < limit; ++i) {
        if (content[i] == '\n') {
            ++line;
            col = 1;
        } else {
            ++col;
        }
    }
    result.line = line;
    result.column = col;
    return result;
}

} // namespace myc
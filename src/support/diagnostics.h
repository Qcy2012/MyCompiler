#pragma once

#include "support/source_manager.h"

#include <string>

namespace myc {

enum class DiagLevel { Error, Warning, Note };

class Diagnostics {
public:
    explicit Diagnostics(SourceManager& sm) : sm_(sm) {}

    // 带位置报告
    void report(DiagLevel level, SourceLocation loc, const std::string& msg);
    // 不带位置报告（如命令行错误）
    void report(DiagLevel level, const std::string& msg);

    bool hasError() const { return errorCount_ > 0; }
    int errorCount() const { return errorCount_; }

private:
    void printPrefix(DiagLevel level);
    SourceManager& sm_;
    int errorCount_ = 0;
};

} // namespace myc
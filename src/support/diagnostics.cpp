#include "support/diagnostics.h"

#include <iostream>

namespace myc {

void Diagnostics::printPrefix(DiagLevel level) {
    switch (level) {
        case DiagLevel::Error:   std::cerr << "error: ";   break;
        case DiagLevel::Warning: std::cerr << "warning: "; break;
        case DiagLevel::Note:    std::cerr << "note: ";    break;
    }
}

void Diagnostics::report(DiagLevel level, SourceLocation loc,
                         const std::string& msg) {
    if (loc.fileId != 0 && loc.fileId < 0xFFFFFFFF) {
        LineColumn lc = sm_.getLineColumn(loc);
        // getPath 对越界 fileId 会 assert，这里先判断
        if (loc.fileId != 0) {
            std::cerr << sm_.getPath(loc.fileId) << ":" << lc.line << ":"
                      << lc.column << ": ";
        }
    }
    printPrefix(level);
    std::cerr << msg << "\n";
    if (level == DiagLevel::Error) ++errorCount_;
}

void Diagnostics::report(DiagLevel level, const std::string& msg) {
    printPrefix(level);
    std::cerr << msg << "\n";
    if (level == DiagLevel::Error) ++errorCount_;
}

} // namespace myc
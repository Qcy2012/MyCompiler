#include "frontend/lexer/lexer.h"
#include "support/diagnostics.h"
#include "support/source_manager.h"

#include <fstream>
#include <iostream>
#include <sstream>

using namespace myc;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: lexer_demo <file.myc>\n";
        return 1;
    }
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) {
        std::cerr << "cannot open: " << argv[1] << "\n";
        return 1;
    }
    std::stringstream ss;
    ss << in.rdbuf();
    std::string source = ss.str();

    SourceManager sm;
    uint32_t fileId = sm.addFile(argv[1], source);
    Diagnostics diag(sm);

    Lexer lexer(fileId, sm.getContent(fileId), diag);
    auto tokens = lexer.tokenize();

    for (const auto& tok : tokens) {
        LineColumn lc = sm.getLineColumn(tok.loc);
        std::cout << lc.line << ":" << lc.column << "  "
                  << tokenKindName(tok.kind);
        if (!tok.text.empty()) {
            std::cout << "  \"" << tok.text << "\"";
        }
        std::cout << "\n";
    }

    if (diag.hasError()) {
        std::cerr << "\n" << diag.errorCount() << " error(s)\n";
        return 1;
    }
    return 0;
}
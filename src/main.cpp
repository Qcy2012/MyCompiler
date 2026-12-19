#include "backend/llvm_backend/emit.h"
#include "backend/llvm_backend/link.h"
#include "frontend/lexer/lexer.h"
#include "frontend/parser/parser.h"
#include "frontend/sema/sema.h"
#include "middle/codegen_ir/ir_gen.h"
#include "support/diagnostics.h"
#include "support/source_manager.h"

#include <llvm/IR/Module.h>
#include <llvm/Support/raw_ostream.h>

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace myc;

namespace {

void printUsage(const char* prog) {
    std::cerr
        << "Usage: " << prog << " <input.myc> [options]\n"
        << "Options:\n"
        << "  -o <path>       Write object file to <path> (default: input with .obj)\n"
        << "  --emit-llvm     Also print generated LLVM IR to stdout\n"
        << "  --link          Link the object file into an executable (.exe)\n"
        << "  -h, --help      Show this help\n";
}

bool readFile(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

std::string defaultOutputPath(const std::string& input) {
    size_t dot = input.find_last_of('.');
    if (dot == std::string::npos) return input + ".obj";
    return input.substr(0, dot) + ".obj";
}

std::string exePathFromObj(const std::string& obj) {
    size_t dot = obj.find_last_of('.');
    if (dot == std::string::npos) return obj + ".exe";
    return obj.substr(0, dot) + ".exe";
}

} // namespace

int main(int argc, char** argv) {
    std::string inputPath;
    std::string outputPath;
    bool emitLLVM = false;
    bool doLink = false;

    // 1. 解析命令行
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--emit-llvm") {
            emitLLVM = true;
        } else if (arg == "--link") {
            doLink = true;
        } else if (arg == "-o") {
            if (i + 1 >= argc) {
                std::cerr << "error: -o requires a path argument\n";
                return 1;
            }
            outputPath = argv[++i];
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "error: unknown option '" << arg << "'\n";
            printUsage(argv[0]);
            return 1;
        } else {
            if (!inputPath.empty()) {
                std::cerr << "error: multiple input files are not supported\n";
                return 1;
            }
            inputPath = arg;
        }
    }

    if (inputPath.empty()) {
        printUsage(argv[0]);
        return 1;
    }
    if (outputPath.empty()) {
        outputPath = defaultOutputPath(inputPath);
    }

    // 2. 读取源文件
    std::string source;
    if (!readFile(inputPath, source)) {
        std::cerr << "error: cannot open input file '" << inputPath << "'\n";
        return 1;
    }

    SourceManager sm;
    uint32_t fileId = sm.addFile(inputPath, source);
    Diagnostics diag(sm);

    // 3. 词法分析
    Lexer lexer(fileId, sm.getContent(fileId), diag);
    auto tokens = lexer.tokenize();
    if (diag.hasError()) {
        std::cerr << diag.errorCount() << " lexical error(s)\n";
        return 1;
    }

    // 4. 语法分析
    Parser parser(std::move(tokens), diag);
    auto decls = parser.parseProgram();
    if (diag.hasError()) {
        std::cerr << diag.errorCount() << " parse error(s)\n";
        return 1;
    }

    // 5. 语义分析
    Sema sema(diag);
    if (!sema.analyze(decls)) {
        std::cerr << diag.errorCount() << " semantic error(s)\n";
        return 1;
    }

    // 6. 生成 LLVM IR
    IRGen irgen(diag);
    auto module = irgen.generate(decls, inputPath);
    if (diag.hasError()) {
        std::cerr << diag.errorCount() << " IR generation error(s)\n";
        return 1;
    }

    if (emitLLVM) {
        std::cout << "\n; === Generated LLVM IR ===\n";
        module->print(llvm::outs(), nullptr);
        std::cout << "\n";
    }

    // 7. 发射目标文件（.obj）
    if (!emitObjectFile(module.get(), outputPath)) {
        std::cerr << "error: failed to emit object file '" << outputPath << "'\n";
        return 1;
    }

    std::cout << "Object file written to: " << outputPath << "\n";

    // 8. 可选：内嵌 LLD 链接为 .exe
    if (doLink) {
        std::string exePath = exePathFromObj(outputPath);
        if (!linkToExecutable(outputPath, exePath)) {
            std::cerr << "error: linking failed\n";
            return 1;
        }
        std::cout << "Executable written to: " << exePath << "\n";
    }

    return 0;
}
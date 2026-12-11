#include "driver/driver.h"
#include "frontend/lexer/lexer.h"
#include "frontend/parser/parser.h"
#include "middle/codegen_ir/ir_gen.h"
#include "backend/llvm_backend/emit.h"
#include "support/source_manager.h"
#include "support/diagnostics.h"

namespace myc {

int runCompiler(const Options& opts) {
    SourceManager sm;
    Diagnostics diag(sm);

    uint32_t fileId = sm.addFile(opts.inputPath, readFile(opts.inputPath));

    Lexer lexer(fileId, sm.getContent(fileId), sm, diag);
    auto tokens = lexer.tokenize();
    if (diag.hasError()) return 1;

    Parser parser(std::move(tokens), diag);
    auto decls = parser.parseProgram();
    if (diag.hasError()) return 1;

    // 语义分析
    Sema sema(diag);
    sema.analyze(decls);
    if (diag.hasError()) return 1;

    // IR 生成
    IRGen irgen(diag);
    auto module = irgen.generate(decls);

    // 后端发射
    return emitObject(module.get(), opts);
}

} // namespace myc
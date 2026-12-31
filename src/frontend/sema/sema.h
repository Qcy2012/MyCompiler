#pragma once

#include "frontend/parser/ast.h"
#include "frontend/sema/symbol_table.h"
#include "support/diagnostics.h"

#include <vector>

namespace myc {

class Sema {
public:
    explicit Sema(Diagnostics& diag) : diag_(diag) {}

    // 入口：对一组顶层声明做语义分析
    // 两遍：先收集函数签名，再检查函数体
    bool analyze(const std::vector<DeclPtr>& decls);

private:
    // 第一遍：收集所有函数声明到全局作用域
    void collectFunctions(const std::vector<DeclPtr>& decls);

    // 第二遍：检查函数体
    void checkFunction(FunctionDecl& fn);
    void checkStmt(Stmt* s);
    void checkBlock(const std::vector<StmtPtr>& body);
    TypeRef::Kind checkExpr(Expr* e);
    TypeRef::Kind checkCall(CallExpr* call);

    Diagnostics& diag_;
    ScopeStack scopes_;
    int loopDepth_ = 0;
};

} // namespace myc
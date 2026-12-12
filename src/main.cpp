#include "frontend/lexer/lexer.h"
#include "frontend/parser/parser.h"
#include "frontend/sema/sema.h"
#include "middle/codegen_ir/ir_gen.h"
#include "support/diagnostics.h"
#include "support/source_manager.h"

#include <fstream>
#include <iostream>
#include <sstream>

#include <llvm/IR/Module.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>

using namespace myc;

static void printIndent(int n) { for (int i = 0; i < n; ++i) std::cout << "  "; }

static void dumpExpr(const Expr* e, int indent);

static void dumpStmt(const Stmt* s, int indent) {
    printIndent(indent);
    switch (s->kind) {
        case Stmt::Kind::LetStmt: {
            auto* l = static_cast<const LetStmt*>(s);
            std::cout << "LetStmt " << l->name << "\n";
            if (l->init) dumpExpr(l->init.get(), indent + 1);
            break;
        }
        case Stmt::Kind::ReturnStmt: {
            auto* r = static_cast<const ReturnStmt*>(s);
            std::cout << "ReturnStmt\n";
            if (r->value) dumpExpr(r->value.get(), indent + 1);
            break;
        }
        case Stmt::Kind::IfStmt: {
            auto* i = static_cast<const IfStmt*>(s);
            std::cout << "IfStmt\n";
            printIndent(indent + 1); std::cout << "cond:\n";
            dumpExpr(i->cond.get(), indent + 2);
            printIndent(indent + 1); std::cout << "then:\n";
            for (auto& st : i->thenBody) dumpStmt(st.get(), indent + 2);
            if (!i->elseBody.empty()) {
                printIndent(indent + 1); std::cout << "else:\n";
                for (auto& st : i->elseBody) dumpStmt(st.get(), indent + 2);
            }
            break;
        }
        case Stmt::Kind::WhileStmt: {
            auto* w = static_cast<const WhileStmt*>(s);
            std::cout << "WhileStmt\n";
            printIndent(indent + 1); std::cout << "cond:\n";
            dumpExpr(w->cond.get(), indent + 2);
            for (auto& st : w->body) dumpStmt(st.get(), indent + 2);
            break;
        }
        case Stmt::Kind::BlockStmt: {
            auto* b = static_cast<const BlockStmt*>(s);
            std::cout << "BlockStmt\n";
            for (auto& st : b->body) dumpStmt(st.get(), indent + 1);
            break;
        }
        case Stmt::Kind::ExprStmt: {
            auto* e = static_cast<const ExprStmt*>(s);
            std::cout << "ExprStmt\n";
            dumpExpr(e->expr.get(), indent + 1);
            break;
        }
    }
}

static void dumpExpr(const Expr* e, int indent) {
    if (!e) return;
    printIndent(indent);
    switch (e->kind) {
        case Expr::Kind::IntLit:
            std::cout << "IntLit " << static_cast<const IntLitExpr*>(e)->value << "\n";
            break;
        case Expr::Kind::FloatLit:
            std::cout << "FloatLit " << static_cast<const FloatLitExpr*>(e)->value << "\n";
            break;
        case Expr::Kind::StringLit:
            std::cout << "StringLit\n";
            break;
        case Expr::Kind::BoolLit:
            std::cout << "BoolLit " << (static_cast<const BoolLitExpr*>(e)->value ? "true" : "false") << "\n";
            break;
        case Expr::Kind::Ident:
            std::cout << "Ident " << static_cast<const IdentExpr*>(e)->name << "\n";
            break;
        case Expr::Kind::Binary: {
            auto* b = static_cast<const BinaryExpr*>(e);
            std::cout << "Binary " << tokenKindName(b->op) << "\n";
            dumpExpr(b->lhs.get(), indent + 1);
            dumpExpr(b->rhs.get(), indent + 1);
            break;
        }
        case Expr::Kind::Unary: {
            auto* u = static_cast<const UnaryExpr*>(e);
            std::cout << "Unary " << tokenKindName(u->op) << "\n";
            dumpExpr(u->operand.get(), indent + 1);
            break;
        }
        case Expr::Kind::Call: {
            auto* c = static_cast<const CallExpr*>(e);
            std::cout << "Call " << c->callee << "\n";
            for (auto& a : c->args) dumpExpr(a.get(), indent + 1);
            break;
        }
    }
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: parser_demo <file.myc>\n";
        return 1;
    }
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) { std::cerr << "cannot open: " << argv[1] << "\n"; return 1; }
    std::stringstream ss; ss << in.rdbuf();
    std::string source = ss.str();

    SourceManager sm;
    uint32_t fileId = sm.addFile(argv[1], source);
    Diagnostics diag(sm);

    Lexer lexer(fileId, sm.getContent(fileId), diag);
    auto tokens = lexer.tokenize();
    if (diag.hasError()) { std::cerr << diag.errorCount() << " lexical error(s)\n"; return 1; }

    Parser parser(std::move(tokens), diag);
    auto decls = parser.parseProgram();
    if (diag.hasError()) { std::cerr << diag.errorCount() << " parse error(s)\n"; return 1; }

    Sema sema(diag);
    if (!sema.analyze(decls)) {
        std::cerr << diag.errorCount() << " semantic error(s)\n";
        return 1;
    }

    // 生成 LLVM IR
    IRGen irgen(diag);
    auto module = irgen.generate(decls, argv[1]);
    if (diag.hasError()) {
        std::cerr << diag.errorCount() << " IR generation error(s)\n";
        return 1;
    }

    std::cout << "\n; === Generated LLVM IR ===\n";
    module->print(llvm::outs(), nullptr);

    // === 新增：将 IR 写入到文件 ===
    std::string outPath = argv[1];
    // 简单粗暴地把扩展名替换成 .ll
    size_t dotPos = outPath.find_last_of('.');
    if (dotPos != std::string::npos) {
        outPath = outPath.substr(0, dotPos) + ".ll";
    } else {
        outPath += ".ll";
    }

    std::error_code EC;
    llvm::raw_fd_ostream outFile(outPath, EC, llvm::sys::fs::OF_Text);
    if (EC) {
        std::cerr << "Could not open file: " << EC.message() << "\n";
        return 1;
    }
    module->print(outFile, nullptr);
    std::cout << "\n; === IR written to " << outPath << " ===\n";

    // for (auto& d : decls) {
    //     if (d->kind == Decl::Kind::Function) {
    //         auto* f = static_cast<FunctionDecl*>(d.get());
    //         std::cout << "fn " << f->name << " (";
    //         for (size_t i = 0; i < f->params.size(); ++i) {
    //             if (i) std::cout << ", ";
    //             std::cout << f->params[i].name;
    //         }
    //         std::cout << ")\n";
    //         for (auto& s : f->body) dumpStmt(s.get(), 1);
    //     }
    // }
    return 0;
}
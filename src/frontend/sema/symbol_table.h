#pragma once

#include "frontend/parser/ast.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace myc {

struct Symbol {
    std::string name;
    TypeRef::Kind type = TypeRef::Kind::Unknown;
    bool isFunction = false;
    // 函数的参数类型和返回类型（仅 isFunction 时有效）
    std::vector<TypeRef::Kind> paramTypes;
    TypeRef::Kind returnType = TypeRef::Kind::Unknown;
    SourceLocation loc;
    bool isVariadic = false;
};

class Scope {
public:
    explicit Scope(Scope* parent = nullptr) : parent_(parent) {}

    // 在当前作用域声明一个符号；重名返回 false
    bool declare(const Symbol& sym);

    // 从当前作用域向外查找
    const Symbol* lookup(const std::string& name) const;

private:
    Scope* parent_;
    std::unordered_map<std::string, Symbol> symbols_;
};

// 作用域栈：进入/离开块时压栈/弹栈
class ScopeStack {
public:
    ScopeStack() { push(); }  // 全局作用域

    void push();
    void pop();
    Scope& current();
    const Symbol* lookup(const std::string& name) const;

private:
    std::vector<std::unique_ptr<Scope>> scopes_;
};

} // namespace myc
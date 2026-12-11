#include "frontend/sema/symbol_table.h"

namespace myc {

bool Scope::declare(const Symbol& sym) {
    if (symbols_.count(sym.name)) return false;
    symbols_.emplace(sym.name, sym);
    return true;
}

const Symbol* Scope::lookup(const std::string& name) const {
    auto it = symbols_.find(name);
    if (it != symbols_.end()) return &it->second;
    return parent_ ? parent_->lookup(name) : nullptr;
}

void ScopeStack::push() {
    scopes_.push_back(std::make_unique<Scope>(scopes_.empty() ? nullptr : scopes_.back().get()));
}

void ScopeStack::pop() {
    if (scopes_.size() > 1) scopes_.pop_back();  // 保留全局作用域
}

Scope& ScopeStack::current() { return *scopes_.back(); }

const Symbol* ScopeStack::lookup(const std::string& name) const {
    return scopes_.back()->lookup(name);
}

} // namespace myc
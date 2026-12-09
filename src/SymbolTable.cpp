#include "../include/SymbolTable.h"

#include <utility>

namespace minic {

SymbolTable::SymbolTable() {
    reset();
}

void SymbolTable::reset() {
    scopes_.clear();
    scopes_.emplace_back(); // Global scope at level 0
}

void SymbolTable::enterScope() {
    scopes_.emplace_back();
}

void SymbolTable::exitScope() {
    if (scopes_.size() > 1) {
        scopes_.pop_back();
    }
}

bool SymbolTable::declare(Symbol symbol) {
    ScopeMap& current = scopes_.back();
    if (current.find(symbol.name) != current.end()) {
        return false;
    }
    symbol.scopeLevel = currentScopeLevel();
    current.emplace(symbol.name, std::move(symbol));
    return true;
}

const Symbol* SymbolTable::lookup(const std::string& name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) {
            return &found->second;
        }
    }
    return nullptr;
}

Symbol* SymbolTable::lookup(const std::string& name) {
    return const_cast<Symbol*>(static_cast<const SymbolTable*>(this)->lookup(name));
}

const Symbol* SymbolTable::lookupCurrentScope(const std::string& name) const {
    const ScopeMap& current = scopes_.back();
    auto found = current.find(name);
    if (found != current.end()) {
        return &found->second;
    }
    return nullptr;
}

int SymbolTable::currentScopeLevel() const {
    return static_cast<int>(scopes_.size()) - 1;
}

std::size_t SymbolTable::scopeCount() const {
    return scopes_.size();
}

} // namespace minic

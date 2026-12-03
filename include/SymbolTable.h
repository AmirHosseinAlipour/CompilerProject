#ifndef MINIC_SYMBOL_TABLE_H
#define MINIC_SYMBOL_TABLE_H

#include "Symbol.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace minic {

/**
 * @brief Stack-of-scopes symbol table supporting nested lexical scopes and shadowing.
 *
 * Scope level 0 represents the global scope. Each call to enterScope() pushes a
 * new scope map; exitScope() removes that scope and all symbols declared in it.
 */
class SymbolTable {
public:
    SymbolTable();

    /**
     * @brief Clears all scopes and resets to a fresh global scope (level 0).
     */
    void reset();

    /**
     * @brief Pushes a new nested scope onto the scope stack.
     */
    void enterScope();

    /**
     * @brief Pops the innermost scope from the stack, removing its symbols.
     *
     * Does not pop the global scope (level 0).
     */
    void exitScope();

    /**
     * @brief Declares a symbol in the current (innermost) scope.
     *
     * Automatically sets symbol.scopeLevel to the current scope depth.
     * @return true if insertion succeeded; false if a symbol with the same name
     *         already exists in the current scope (redeclaration).
     */
    bool declare(Symbol symbol);

    /**
     * @brief Searches for a symbol from innermost scope outward to global scope.
     *
     * Implements lexical shadowing: inner declarations hide outer ones with the
     * same name. Returns nullptr if not found.
     */
    const Symbol* lookup(const std::string& name) const;
    Symbol* lookup(const std::string& name);

    /**
     * @brief Searches only the current (innermost) scope for a symbol.
     */
    const Symbol* lookupCurrentScope(const std::string& name) const;

    /**
     * @brief Returns the nesting depth of the current scope (0 = global).
     */
    int currentScopeLevel() const;

    /**
     * @brief Returns the number of active scopes on the stack.
     */
    std::size_t scopeCount() const;

private:
    using ScopeMap = std::unordered_map<std::string, Symbol>;
    std::vector<ScopeMap> scopes_;
};

} // namespace minic

#endif // MINIC_SYMBOL_TABLE_H

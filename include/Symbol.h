#ifndef MINIC_SYMBOL_H
#define MINIC_SYMBOL_H

#include "AST.h"

#include <string>
#include <vector>

namespace minic {

/**
 * @brief Entity kind stored in the Symbol Table.
 */
enum class SymbolKind {
    VARIABLE,
    CONSTANT,
    PARAMETER,
    FUNCTION
};

/**
 * @brief Converts a SymbolKind enum value to a human-readable string.
 */
inline const char* symbolKindToString(SymbolKind kind) {
    switch (kind) {
        case SymbolKind::VARIABLE:  return "VARIABLE";
        case SymbolKind::CONSTANT:  return "CONSTANT";
        case SymbolKind::PARAMETER: return "PARAMETER";
        case SymbolKind::FUNCTION:  return "FUNCTION";
    }
    return "UNKNOWN";
}

/**
 * @brief Holds semantic and scoping metadata for a variable, constant, parameter, or function.
 */
struct Symbol {
    std::string name;
    DataType dataType;
    SymbolKind kind;
    int scopeLevel;
    int line;
    int column;

    // Variable / constant / array metadata
    bool isConst;
    bool isArray;
    int arraySize;
    bool hasInitialValue;
    std::string initialValue;

    // Function signature metadata
    std::vector<DataType> paramTypes;

    Symbol()
        : dataType(DataType::UNKNOWN),
          kind(SymbolKind::VARIABLE),
          scopeLevel(0),
          line(0),
          column(0),
          isConst(false),
          isArray(false),
          arraySize(0),
          hasInitialValue(false) {}
};

} // namespace minic

#endif // MINIC_SYMBOL_H

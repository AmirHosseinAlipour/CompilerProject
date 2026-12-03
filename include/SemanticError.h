#ifndef MINIC_SEMANTIC_ERROR_H
#define MINIC_SEMANTIC_ERROR_H

#include <string>

namespace minic {

/**
 * @brief Categories of semantic errors detected during MiniC semantic analysis.
 */
enum class SemanticErrorType {
    UNDECLARED_IDENTIFIER,
    UNDECLARED_FUNCTION,
    REDECLARATION,
    TYPE_MISMATCH,
    INVALID_CONDITION_TYPE,
    INVALID_ARRAY_ACCESS,
    CONST_REASSIGNMENT,
    INVALID_LVALUE,
    ARGUMENT_COUNT_MISMATCH,
    INVALID_RETURN,
    INVALID_CONTROL_FLOW,
    NOT_CALLABLE
};

/**
 * @brief Converts a SemanticErrorType enum value to a human-readable string.
 */
inline const char* semanticErrorTypeToString(SemanticErrorType type) {
    switch (type) {
        case SemanticErrorType::UNDECLARED_IDENTIFIER:   return "Undeclared Identifier";
        case SemanticErrorType::UNDECLARED_FUNCTION:     return "Undeclared Function";
        case SemanticErrorType::REDECLARATION:           return "Redeclaration";
        case SemanticErrorType::TYPE_MISMATCH:           return "Type Mismatch";
        case SemanticErrorType::INVALID_CONDITION_TYPE:  return "Invalid Condition Type";
        case SemanticErrorType::INVALID_ARRAY_ACCESS:    return "Invalid Array Access";
        case SemanticErrorType::CONST_REASSIGNMENT:      return "Constant Reassignment";
        case SemanticErrorType::INVALID_LVALUE:          return "Invalid L-Value";
        case SemanticErrorType::ARGUMENT_COUNT_MISMATCH: return "Argument Count Mismatch";
        case SemanticErrorType::INVALID_RETURN:          return "Invalid Return";
        case SemanticErrorType::INVALID_CONTROL_FLOW:    return "Invalid Control Flow";
        case SemanticErrorType::NOT_CALLABLE:            return "Not Callable";
    }
    return "Semantic Error";
}

/**
 * @brief Detailed record of a semantic error with source coordinates.
 */
struct SemanticError {
    SemanticErrorType type;
    std::string message;
    std::string lexeme;
    int line;
    int column;
};

} // namespace minic

#endif // MINIC_SEMANTIC_ERROR_H

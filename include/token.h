#ifndef MINIC_TOKEN_H
#define MINIC_TOKEN_H

#include <string>

namespace minic {

/**
 * @brief Token categories produced by the MiniC lexical analyzer.
 *
 * Matches the 43 scanner output token types defined in the MiniC specification
 * plus END_OF_FILE to mark the end of the token stream.
 */
enum class TokenType {
    // Keywords (15)
    INT,
    FLOAT,
    BOOL,
    BREAK,
    CONTINUE,
    VOID,
    FINAL,
    IF,
    ELSE,
    WHILE,
    FOR,
    RETURN,
    PRINT,
    TRUE,
    FALSE,

    // Identifiers and Literals (3)
    IDENTIFIER,
    INTEGER_LITERAL,
    FLOAT_LITERAL,

    // Arithmetic Operators (5)
    PLUS,
    MINUS,
    MULTIPLY,
    DIVIDE,
    MODULO,

    // Relational Operators (6)
    EQUAL,
    NOT_EQUAL,
    LESS,
    GREATER,
    LESS_EQUAL,
    GREATER_EQUAL,

    // Logical Operators (3)
    AND,
    OR,
    NOT,

    // Assignment and Increment/Decrement (3)
    ASSIGN,
    INCREMENT,
    DECREMENT,

    // Delimiters (8)
    LPAREN,
    RPAREN,
    LBRACE,
    RBRACE,
    LBRACKET,
    RBRACKET,
    SEMICOLON,
    COMMA,

    // End of input stream
    END_OF_FILE
};

/**
 * @brief Represents a single lexical token with its source coordinates.
 */
struct Token {
    TokenType type;
    std::string lexeme;
    int line;
    int column;
};

/**
 * @brief Converts a TokenType enum value to its canonical string name.
 */
inline const char* tokenTypeToString(TokenType type) {
    switch (type) {
        case TokenType::INT:             return "INT";
        case TokenType::FLOAT:           return "FLOAT";
        case TokenType::BOOL:            return "BOOL";
        case TokenType::BREAK:           return "BREAK";
        case TokenType::CONTINUE:        return "CONTINUE";
        case TokenType::VOID:            return "VOID";
        case TokenType::FINAL:           return "FINAL";
        case TokenType::IF:              return "IF";
        case TokenType::ELSE:            return "ELSE";
        case TokenType::WHILE:           return "WHILE";
        case TokenType::FOR:             return "FOR";
        case TokenType::RETURN:          return "RETURN";
        case TokenType::PRINT:           return "PRINT";
        case TokenType::TRUE:            return "TRUE";
        case TokenType::FALSE:           return "FALSE";
        case TokenType::IDENTIFIER:      return "IDENTIFIER";
        case TokenType::INTEGER_LITERAL: return "INTEGER_LITERAL";
        case TokenType::FLOAT_LITERAL:   return "FLOAT_LITERAL";
        case TokenType::PLUS:            return "PLUS";
        case TokenType::MINUS:           return "MINUS";
        case TokenType::MULTIPLY:        return "MULTIPLY";
        case TokenType::DIVIDE:          return "DIVIDE";
        case TokenType::MODULO:          return "MODULO";
        case TokenType::EQUAL:           return "EQUAL";
        case TokenType::NOT_EQUAL:       return "NOT_EQUAL";
        case TokenType::LESS:            return "LESS";
        case TokenType::GREATER:         return "GREATER";
        case TokenType::LESS_EQUAL:      return "LESS_EQUAL";
        case TokenType::GREATER_EQUAL:   return "GREATER_EQUAL";
        case TokenType::AND:             return "AND";
        case TokenType::OR:              return "OR";
        case TokenType::NOT:             return "NOT";
        case TokenType::ASSIGN:          return "ASSIGN";
        case TokenType::INCREMENT:       return "INCREMENT";
        case TokenType::DECREMENT:       return "DECREMENT";
        case TokenType::LPAREN:          return "LPAREN";
        case TokenType::RPAREN:          return "RPAREN";
        case TokenType::LBRACE:          return "LBRACE";
        case TokenType::RBRACE:          return "RBRACE";
        case TokenType::LBRACKET:        return "LBRACKET";
        case TokenType::RBRACKET:        return "RBRACKET";
        case TokenType::SEMICOLON:       return "SEMICOLON";
        case TokenType::COMMA:           return "COMMA";
        case TokenType::END_OF_FILE:     return "END_OF_FILE";
    }
    return "UNKNOWN";
}

} // namespace minic

#endif // MINIC_TOKEN_H

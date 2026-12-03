#ifndef MINIC_LEXER_H
#define MINIC_LEXER_H

#include "token.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace minic {

/**
 * @brief Categories of lexical errors detected by the MiniC scanner.
 */
enum class LexicalErrorType {
    ILLEGAL_CHARACTER,
    UNTERMINATED_COMMENT,
    INVALID_IDENTIFIER,
    INVALID_NUMBER,
    UNKNOWN_TOKEN
};

/**
 * @brief Converts a LexicalErrorType enum value to a human-readable label.
 */
inline const char* lexicalErrorTypeToString(LexicalErrorType type) {
    switch (type) {
        case LexicalErrorType::ILLEGAL_CHARACTER:    return "Illegal Character";
        case LexicalErrorType::UNTERMINATED_COMMENT: return "Unterminated Comment";
        case LexicalErrorType::INVALID_IDENTIFIER:   return "Invalid Identifier";
        case LexicalErrorType::INVALID_NUMBER:       return "Invalid Number";
        case LexicalErrorType::UNKNOWN_TOKEN:        return "Unknown Token";
    }
    return "Lexical Error";
}

/**
 * @brief Detailed record of a lexical error with its exact source location.
 */
struct LexicalError {
    LexicalErrorType type;
    std::string message;
    std::string lexeme;
    int line;
    int column;
};

/**
 * @brief Table-driven maximal-munch DFA lexical analyzer for MiniC.
 *
 * Uses the 109-state x 44-character-class merged DFA together with the
 * Failed[state, InputPos] memoization algorithm (Cooper & Torczon) and
 * reports lexical errors with exact line and column coordinates.
 */
class Lexer {
public:
    static constexpr int NUM_STATES = 109;
    static constexpr int NUM_CLASSES = 44;

    static constexpr int STATE_START = 0;        // Q0
    static constexpr int STATE_ERROR = 1;        // Q1 (SE)
    static constexpr int STATE_BAD = -1;         // Stack sentinel (bad)

    /**
     * @brief Constructs a Lexer for the given source text (no EOF char required).
     */
    explicit Lexer(std::string source);

    /**
     * @brief Runs the DFA scanner over the entire input and produces tokens.
     *
     * Whitespace and comments are skipped. Lexical errors are collected in
     * getErrors() while scanning continues, and an END_OF_FILE token is
     * appended at the end.
     */
    std::vector<Token> tokenize();

    /**
     * @brief Returns all lexical errors recorded during the last tokenize() run.
     */
    const std::vector<LexicalError>& getErrors() const;

    /**
     * @brief Returns true if any lexical errors were recorded.
     */
    bool hasErrors() const;

    /**
     * @brief Maps an input byte to its DFA character class (C00..C43).
     */
    static int charCat(char ch);

    /**
     * @brief Exposes the DFA transition table [state][class] for testing/inspection.
     */
    static int transition(int state, int charClass);

private:
    enum class AcceptKind {
        NONE,
        TOKEN,
        SKIP_WHITESPACE,
        SKIP_COMMENT
    };

    struct StateAction {
        AcceptKind kind;
        TokenType tokenType;
    };

    struct StackFrame {
        int state;
        std::size_t inputPos;
    };

    void initializeScanner();
    bool atEOF() const;
    char nextChar();
    void rollBackChar();
    void advanceCursorOnly();

    bool isFailed(int state, std::size_t inputPos) const;
    void setFailed(int state, std::size_t inputPos);

    static bool isAccepting(int state);
    static const StateAction& actionForState(int state);
    static void ensureTablesInitialized();

    void handleLexicalFailure(int startLine, int startCol);
    bool validateNumericLiteral(TokenType type, const std::string& lexeme, int line, int column);
    void reportError(LexicalErrorType type,
                     const std::string& message,
                     const std::string& lexeme,
                     int line,
                     int column);

    std::string source_;
    std::size_t cursor_;
    std::size_t inputPos_;
    int line_;
    int column_;

    // History of (line, column) before each character consumed in the current token scan
    std::vector<std::pair<int, int>> posHistory_;
    // Flattened Failed[state][inputPos] table of size NUM_STATES * (source_.size() + 1)
    std::vector<std::uint8_t> failed_;
    std::vector<LexicalError> errors_;

    static int transitionTable_[NUM_STATES][NUM_CLASSES];
    static StateAction stateActions_[NUM_STATES];
    static bool tablesInitialized_;
};

} // namespace minic

#endif // MINIC_LEXER_H

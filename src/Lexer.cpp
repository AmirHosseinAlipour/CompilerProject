#include "../include/Lexer.h"

#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace minic {

namespace {

// Character class indices (C00 .. C43) matching Section 4.1 of Lexer.md
enum CharClass {
    C_OTHER = 0,      // C00: other ASCII and non-ASCII except '.'
    C_SPACE_TAB = 1,  // C01: ' ', '\t'
    C_NEWLINE = 2,    // C02: '\r', '\n'
    C_BANG = 3,       // C03: '!'
    C_PERCENT = 4,    // C04: '%'
    C_AMP = 5,        // C05: '&'
    C_LPAREN = 6,     // C06: '('
    C_RPAREN = 7,     // C07: ')'
    C_STAR = 8,       // C08: '*'
    C_PLUS = 9,       // C09: '+'
    C_COMMA = 10,     // C10: ','
    C_MINUS = 11,     // C11: '-'
    C_SLASH = 12,     // C12: '/'
    C_DIGIT = 13,     // C13: '0'-'9'
    C_SEMI = 14,      // C14: ';'
    C_LESS = 15,      // C15: '<'
    C_EQUAL = 16,     // C16: '='
    C_GREATER = 17,   // C17: '>'
    C_ID_OTHER = 18,  // C18: A-Z, '_', g, j, m, q, x, y, z
    C_LBRACKET = 19,  // C19: '['
    C_RBRACKET = 20,  // C20: ']'
    C_A = 21,         // C21: 'a'
    C_B = 22,         // C22: 'b'
    C_D = 23,         // C23: 'd'
    C_E = 24,         // C24: 'e'
    C_F = 25,         // C25: 'f'
    C_H = 26,         // C26: 'h'
    C_I = 27,         // C27: 'i'
    C_L = 28,         // C28: 'l'
    C_N = 29,         // C29: 'n'
    C_O = 30,         // C30: 'o'
    C_P = 31,         // C31: 'p'
    C_R = 32,         // C32: 'r'
    C_S = 33,         // C33: 's'
    C_T = 34,         // C34: 't'
    C_U = 35,         // C35: 'u'
    C_V = 36,         // C36: 'v'
    C_W = 37,         // C37: 'w'
    C_LBRACE = 38,    // C38: '{'
    C_PIPE = 39,      // C39: '|'
    C_RBRACE = 40,    // C40: '}'
    C_DOT = 41,       // C41: '.'
    C_C = 42,         // C42: 'c'
    C_K = 43          // C43: 'k'
};

constexpr int Q_BLOCK0 = 40;
constexpr int Q_BLOCK1 = 61;

bool isIdentifierClass(int charClass) {
    return charClass == C_DIGIT ||
           charClass == C_ID_OTHER ||
           (charClass >= C_A && charClass <= C_W) ||
           charClass == C_C ||
           charClass == C_K;
}

bool isIdentifierTrieState(int state) {
    if (state == 18) return true;
    if (state >= 21 && state <= 32) return true;
    if (state >= 45 && state <= 59) return true;
    if (state >= 62 && state <= 74) return true;
    if (state >= 76 && state <= 94) return true;
    if (state >= 97 && state <= 108) return true;
    return false;
}

bool isAsciiDigit(char ch) {
    return ch >= '0' && ch <= '9';
}

std::string formatCharForMessage(char ch) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch >= 32 && uch < 127) {
        return std::string("'") + ch + "'";
    }
    std::ostringstream oss;
    oss << "0x" << std::hex << std::uppercase << std::setw(2) << std::setfill('0')
        << static_cast<int>(uch);
    return oss.str();
}

} // namespace

int Lexer::transitionTable_[Lexer::NUM_STATES][Lexer::NUM_CLASSES];
Lexer::StateAction Lexer::stateActions_[Lexer::NUM_STATES];
bool Lexer::tablesInitialized_ = false;

void Lexer::ensureTablesInitialized() {
    if (tablesInitialized_) {
        return;
    }

    // Default all transitions to STATE_ERROR (Q1 / SE) and all states to non-accepting.
    for (int s = 0; s < NUM_STATES; ++s) {
        stateActions_[s] = {AcceptKind::NONE, TokenType::END_OF_FILE};
        for (int c = 0; c < NUM_CLASSES; ++c) {
            transitionTable_[s][c] = STATE_ERROR;
        }
    }

    // Default identifier/keyword trie transitions: any identifier char leads to Q18.
    for (int s = 0; s < NUM_STATES; ++s) {
        if (isIdentifierTrieState(s)) {
            stateActions_[s] = {AcceptKind::TOKEN, TokenType::IDENTIFIER};
            for (int c = 0; c < NUM_CLASSES; ++c) {
                if (isIdentifierClass(c)) {
                    transitionTable_[s][c] = 18;
                }
            }
        }
    }

    // Q0 (Start) transitions
    const std::pair<int, int> q0Transitions[] = {
        {C_SPACE_TAB, 2}, {C_NEWLINE, 2},   {C_BANG, 3},      {C_PERCENT, 4},
        {C_AMP, 5},       {C_LPAREN, 6},    {C_RPAREN, 7},    {C_STAR, 8},
        {C_PLUS, 9},      {C_COMMA, 10},    {C_MINUS, 11},    {C_SLASH, 12},
        {C_DIGIT, 13},    {C_SEMI, 14},     {C_LESS, 15},     {C_EQUAL, 16},
        {C_GREATER, 17},  {C_ID_OTHER, 18}, {C_LBRACKET, 19}, {C_RBRACKET, 20},
        {C_A, 21},        {C_B, 22},        {C_D, 18},        {C_E, 23},
        {C_F, 24},        {C_H, 18},        {C_I, 25},        {C_L, 18},
        {C_N, 26},        {C_O, 27},        {C_P, 28},        {C_R, 29},
        {C_S, 18},        {C_T, 30},        {C_U, 18},        {C_V, 31},
        {C_W, 32},        {C_LBRACE, 33},   {C_PIPE, 34},     {C_RBRACE, 35},
        {C_C, 97},        {C_K, 18}
    };
    for (const auto& edge : q0Transitions) {
        transitionTable_[0][edge.first] = edge.second;
    }

    // Whitespace (Q2)
    transitionTable_[2][C_SPACE_TAB] = 2;
    transitionTable_[2][C_NEWLINE] = 2;

    // Operators and numeric literals
    transitionTable_[3][C_EQUAL] = 36;    // !=
    transitionTable_[5][C_AMP] = 37;      // &&
    transitionTable_[9][C_PLUS] = 38;     // ++
    transitionTable_[11][C_MINUS] = 39;   // --
    transitionTable_[12][C_STAR] = 40;    // /*
    transitionTable_[12][C_SLASH] = 41;   // //
    transitionTable_[13][C_DIGIT] = 13;   // IntLit digits
    transitionTable_[13][C_DOT] = 95;     // IntLit '.' -> FloatDot
    transitionTable_[15][C_EQUAL] = 42;   // <=
    transitionTable_[16][C_EQUAL] = 43;   // ==
    transitionTable_[17][C_EQUAL] = 44;   // >=
    transitionTable_[34][C_PIPE] = 60;    // ||
    transitionTable_[95][C_DIGIT] = 96;   // FloatLit first fractional digit
    transitionTable_[96][C_DIGIT] = 96;   // FloatLit remaining fractional digits

    // Comments: single-line (Q41) and multi-line (Q40, Q61)
    for (int c = 0; c < NUM_CLASSES; ++c) {
        transitionTable_[40][c] = (c == C_STAR) ? 61 : 40;
        transitionTable_[41][c] = (c == C_NEWLINE) ? STATE_ERROR : 41;
        if (c == C_STAR) {
            transitionTable_[61][c] = 61;
        } else if (c == C_SLASH) {
            transitionTable_[61][c] = 75;
        } else {
            transitionTable_[61][c] = 40;
        }
    }

    // Keyword trie continuation edges (overwriting default Q18 edges)
    struct TrieEdge {
        int from;
        int charClass;
        int to;
    };
    const TrieEdge keywordEdges[] = {
        {21, C_N, 45},   // a -> an
        {45, C_D, 62},   // an -> and

        {22, C_O, 46},   // b -> bo
        {46, C_O, 63},   // bo -> boo
        {63, C_L, 76},   // boo -> bool
        {22, C_R, 105},  // b -> br
        {105, C_E, 106}, // br -> bre
        {106, C_A, 107}, // bre -> brea
        {107, C_K, 108}, // brea -> break

        {97, C_O, 98},   // c -> co
        {98, C_N, 99},   // co -> con
        {99, C_T, 100},  // con -> cont
        {100, C_I, 101}, // cont -> conti
        {101, C_N, 102}, // conti -> contin
        {102, C_U, 103}, // contin -> continu
        {103, C_E, 104}, // continu -> continue

        {23, C_L, 47},   // e -> el
        {47, C_S, 64},   // el -> els
        {64, C_E, 77},   // els -> else

        {24, C_A, 48},   // f -> fa
        {48, C_L, 65},   // fa -> fal
        {65, C_S, 78},   // fal -> fals
        {78, C_E, 85},   // fals -> false

        {24, C_I, 49},   // f -> fi
        {49, C_N, 66},   // fi -> fin
        {66, C_A, 79},   // fin -> fina
        {79, C_L, 86},   // fina -> final

        {24, C_L, 91},   // f -> fl
        {91, C_O, 92},   // fl -> flo
        {92, C_A, 93},   // flo -> floa
        {93, C_T, 94},   // floa -> float

        {24, C_O, 50},   // f -> fo
        {50, C_R, 67},   // fo -> for

        {25, C_F, 51},   // i -> if
        {25, C_N, 52},   // i -> in
        {52, C_T, 68},   // in -> int

        {26, C_O, 53},   // n -> no
        {53, C_T, 69},   // no -> not

        {27, C_R, 54},   // o -> or

        {28, C_R, 55},   // p -> pr
        {55, C_I, 70},   // pr -> pri
        {70, C_N, 80},   // pri -> prin
        {80, C_T, 87},   // prin -> print

        {29, C_E, 56},   // r -> re
        {56, C_T, 71},   // re -> ret
        {71, C_U, 81},   // ret -> retu
        {81, C_R, 88},   // retu -> retur
        {88, C_N, 90},   // retur -> return

        {30, C_R, 57},   // t -> tr
        {57, C_U, 72},   // tr -> tru
        {72, C_E, 82},   // tru -> true

        {31, C_O, 58},   // v -> vo
        {58, C_I, 73},   // vo -> voi
        {73, C_D, 83},   // voi -> void

        {32, C_H, 59},   // w -> wh
        {59, C_I, 74},   // wh -> whi
        {74, C_L, 84},   // whi -> whil
        {84, C_E, 89}    // whil -> while
    };
    for (const auto& edge : keywordEdges) {
        transitionTable_[edge.from][edge.charClass] = edge.to;
    }

    // Accepting state labels (Section 4.2 of Lexer.md)
    stateActions_[2]   = {AcceptKind::SKIP_WHITESPACE, TokenType::END_OF_FILE};
    stateActions_[3]   = {AcceptKind::TOKEN, TokenType::NOT};
    stateActions_[4]   = {AcceptKind::TOKEN, TokenType::MODULO};
    stateActions_[6]   = {AcceptKind::TOKEN, TokenType::LPAREN};
    stateActions_[7]   = {AcceptKind::TOKEN, TokenType::RPAREN};
    stateActions_[8]   = {AcceptKind::TOKEN, TokenType::MULTIPLY};
    stateActions_[9]   = {AcceptKind::TOKEN, TokenType::PLUS};
    stateActions_[10]  = {AcceptKind::TOKEN, TokenType::COMMA};
    stateActions_[11]  = {AcceptKind::TOKEN, TokenType::MINUS};
    stateActions_[12]  = {AcceptKind::TOKEN, TokenType::DIVIDE};
    stateActions_[13]  = {AcceptKind::TOKEN, TokenType::INTEGER_LITERAL};
    stateActions_[14]  = {AcceptKind::TOKEN, TokenType::SEMICOLON};
    stateActions_[15]  = {AcceptKind::TOKEN, TokenType::LESS};
    stateActions_[16]  = {AcceptKind::TOKEN, TokenType::ASSIGN};
    stateActions_[17]  = {AcceptKind::TOKEN, TokenType::GREATER};
    stateActions_[19]  = {AcceptKind::TOKEN, TokenType::LBRACKET};
    stateActions_[20]  = {AcceptKind::TOKEN, TokenType::RBRACKET};
    stateActions_[33]  = {AcceptKind::TOKEN, TokenType::LBRACE};
    stateActions_[35]  = {AcceptKind::TOKEN, TokenType::RBRACE};
    stateActions_[36]  = {AcceptKind::TOKEN, TokenType::NOT_EQUAL};
    stateActions_[37]  = {AcceptKind::TOKEN, TokenType::AND};
    stateActions_[38]  = {AcceptKind::TOKEN, TokenType::INCREMENT};
    stateActions_[39]  = {AcceptKind::TOKEN, TokenType::DECREMENT};
    stateActions_[41]  = {AcceptKind::SKIP_COMMENT, TokenType::END_OF_FILE};
    stateActions_[42]  = {AcceptKind::TOKEN, TokenType::LESS_EQUAL};
    stateActions_[43]  = {AcceptKind::TOKEN, TokenType::EQUAL};
    stateActions_[44]  = {AcceptKind::TOKEN, TokenType::GREATER_EQUAL};
    stateActions_[51]  = {AcceptKind::TOKEN, TokenType::IF};
    stateActions_[54]  = {AcceptKind::TOKEN, TokenType::OR};
    stateActions_[60]  = {AcceptKind::TOKEN, TokenType::OR};
    stateActions_[62]  = {AcceptKind::TOKEN, TokenType::AND};
    stateActions_[67]  = {AcceptKind::TOKEN, TokenType::FOR};
    stateActions_[68]  = {AcceptKind::TOKEN, TokenType::INT};
    stateActions_[69]  = {AcceptKind::TOKEN, TokenType::NOT};
    stateActions_[75]  = {AcceptKind::SKIP_COMMENT, TokenType::END_OF_FILE};
    stateActions_[76]  = {AcceptKind::TOKEN, TokenType::BOOL};
    stateActions_[77]  = {AcceptKind::TOKEN, TokenType::ELSE};
    stateActions_[82]  = {AcceptKind::TOKEN, TokenType::TRUE};
    stateActions_[83]  = {AcceptKind::TOKEN, TokenType::VOID};
    stateActions_[85]  = {AcceptKind::TOKEN, TokenType::FALSE};
    stateActions_[86]  = {AcceptKind::TOKEN, TokenType::FINAL};
    stateActions_[87]  = {AcceptKind::TOKEN, TokenType::PRINT};
    stateActions_[89]  = {AcceptKind::TOKEN, TokenType::WHILE};
    stateActions_[90]  = {AcceptKind::TOKEN, TokenType::RETURN};
    stateActions_[94]  = {AcceptKind::TOKEN, TokenType::FLOAT};
    stateActions_[96]  = {AcceptKind::TOKEN, TokenType::FLOAT_LITERAL};
    stateActions_[104] = {AcceptKind::TOKEN, TokenType::CONTINUE};
    stateActions_[108] = {AcceptKind::TOKEN, TokenType::BREAK};

    tablesInitialized_ = true;
}

int Lexer::charCat(char ch) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch == ' ' || uch == '\t') return C_SPACE_TAB;
    if (uch == '\r' || uch == '\n') return C_NEWLINE;
    if (uch >= '0' && uch <= '9') return C_DIGIT;
    if ((uch >= 'A' && uch <= 'Z') || uch == '_') return C_ID_OTHER;

    switch (uch) {
        case '!': return C_BANG;
        case '%': return C_PERCENT;
        case '&': return C_AMP;
        case '(': return C_LPAREN;
        case ')': return C_RPAREN;
        case '*': return C_STAR;
        case '+': return C_PLUS;
        case ',': return C_COMMA;
        case '-': return C_MINUS;
        case '/': return C_SLASH;
        case ';': return C_SEMI;
        case '<': return C_LESS;
        case '=': return C_EQUAL;
        case '>': return C_GREATER;
        case '[': return C_LBRACKET;
        case ']': return C_RBRACKET;
        case 'a': return C_A;
        case 'b': return C_B;
        case 'c': return C_C;
        case 'd': return C_D;
        case 'e': return C_E;
        case 'f': return C_F;
        case 'h': return C_H;
        case 'i': return C_I;
        case 'k': return C_K;
        case 'l': return C_L;
        case 'n': return C_N;
        case 'o': return C_O;
        case 'p': return C_P;
        case 'r': return C_R;
        case 's': return C_S;
        case 't': return C_T;
        case 'u': return C_U;
        case 'v': return C_V;
        case 'w': return C_W;
        case '{': return C_LBRACE;
        case '|': return C_PIPE;
        case '}': return C_RBRACE;
        case '.': return C_DOT;
        case 'g':
        case 'j':
        case 'm':
        case 'q':
        case 'x':
        case 'y':
        case 'z':
            return C_ID_OTHER;
        default:
            return C_OTHER;
    }
}

int Lexer::transition(int state, int charClass) {
    ensureTablesInitialized();
    if (state < 0 || state >= NUM_STATES || charClass < 0 || charClass >= NUM_CLASSES) {
        return STATE_ERROR;
    }
    return transitionTable_[state][charClass];
}

bool Lexer::isAccepting(int state) {
    if (state < 0 || state >= NUM_STATES) {
        return false;
    }
    return stateActions_[state].kind != AcceptKind::NONE;
}

const Lexer::StateAction& Lexer::actionForState(int state) {
    return stateActions_[state];
}

Lexer::Lexer(std::string source)
    : source_(std::move(source)),
      cursor_(0),
      inputPos_(0),
      line_(1),
      column_(1) {
    ensureTablesInitialized();
    initializeScanner();
}

void Lexer::initializeScanner() {
    cursor_ = 0;
    inputPos_ = 0;
    line_ = 1;
    column_ = 1;
    posHistory_.clear();
    errors_.clear();
    failed_.assign(static_cast<std::size_t>(NUM_STATES) * (source_.size() + 1), 0);
}

bool Lexer::atEOF() const {
    return cursor_ >= source_.size();
}

char Lexer::nextChar() {
    posHistory_.push_back({line_, column_});
    const char ch = source_[cursor_];
    if (ch == '\r') {
        line_ += 1;
        column_ = 1;
    } else if (ch == '\n') {
        if (cursor_ == 0 || source_[cursor_ - 1] != '\r') {
            line_ += 1;
            column_ = 1;
        }
    } else {
        column_ += 1;
    }
    cursor_ += 1;
    return ch;
}

void Lexer::rollBackChar() {
    cursor_ -= 1;
    line_ = posHistory_.back().first;
    column_ = posHistory_.back().second;
    posHistory_.pop_back();
}

void Lexer::advanceCursorOnly() {
    posHistory_.clear();
    nextChar();
    posHistory_.clear();
}

bool Lexer::isFailed(int state, std::size_t inputPos) const {
    if (state < 0 || state >= NUM_STATES || inputPos > source_.size()) {
        return false;
    }
    return failed_[static_cast<std::size_t>(state) * (source_.size() + 1) + inputPos] != 0;
}

void Lexer::setFailed(int state, std::size_t inputPos) {
    if (state < 0 || state >= NUM_STATES || inputPos > source_.size()) {
        return;
    }
    failed_[static_cast<std::size_t>(state) * (source_.size() + 1) + inputPos] = 1;
}

void Lexer::reportError(LexicalErrorType type,
                        const std::string& message,
                        const std::string& lexeme,
                        int line,
                        int column) {
    errors_.push_back(LexicalError{type, message, lexeme, line, column});
}

bool Lexer::validateNumericLiteral(TokenType type,
                                   const std::string& lexeme,
                                   int line,
                                   int column) {
    if (type == TokenType::INTEGER_LITERAL) {
        unsigned long long value = 0;
        const unsigned long long maxInt =
            static_cast<unsigned long long>(std::numeric_limits<std::int32_t>::max());
        for (char ch : lexeme) {
            const unsigned long long digit = static_cast<unsigned long long>(ch - '0');
            if (value > (maxInt - digit) / 10ULL) {
                reportError(
                    LexicalErrorType::INVALID_NUMBER,
                    "Integer literal '" + lexeme + "' exceeds 32-bit signed int range",
                    lexeme,
                    line,
                    column);
                return false;
            }
            value = value * 10ULL + digit;
        }
        return true;
    }

    if (type == TokenType::FLOAT_LITERAL) {
        errno = 0;
        char* endPtr = nullptr;
        const float value = std::strtof(lexeme.c_str(), &endPtr);
        if ((errno == ERANGE && !std::isfinite(value)) || !std::isfinite(value)) {
            reportError(
                LexicalErrorType::INVALID_NUMBER,
                "Float literal '" + lexeme + "' exceeds 32-bit float range",
                lexeme,
                line,
                column);
            return false;
        }
        return true;
    }

    return true;
}

void Lexer::handleLexicalFailure(int startLine, int startCol) {
    const char offending = source_[cursor_];
    const std::string offendingStr(1, offending);

    if (offending == '&') {
        reportError(
            LexicalErrorType::UNKNOWN_TOKEN,
            "Unexpected '&'; expected '&' to form '&&'",
            offendingStr,
            startLine,
            startCol);
    } else if (offending == '|') {
        reportError(
            LexicalErrorType::UNKNOWN_TOKEN,
            "Unexpected '|'; expected '|' to form '||'",
            offendingStr,
            startLine,
            startCol);
    } else if (offending == '.') {
        const bool prevIsDigit = (cursor_ > 0 && isAsciiDigit(source_[cursor_ - 1]));
        const bool nextIsDigit = (cursor_ + 1 < source_.size() && isAsciiDigit(source_[cursor_ + 1]));
        if (prevIsDigit && nextIsDigit) {
            reportError(
                LexicalErrorType::INVALID_NUMBER,
                "Invalid number: unexpected '.' inside numeric literal",
                offendingStr,
                startLine,
                startCol);
        } else if (prevIsDigit && !nextIsDigit) {
            reportError(
                LexicalErrorType::INVALID_NUMBER,
                "Invalid number: unexpected '.' without fractional digits",
                offendingStr,
                startLine,
                startCol);
        } else if (nextIsDigit) {
            reportError(
                LexicalErrorType::INVALID_NUMBER,
                "Invalid number: expected digit before '.'",
                offendingStr,
                startLine,
                startCol);
        } else {
            reportError(
                LexicalErrorType::ILLEGAL_CHARACTER,
                "Invalid character '.'",
                offendingStr,
                startLine,
                startCol);
        }
    } else {
        reportError(
            LexicalErrorType::ILLEGAL_CHARACTER,
            "Invalid character " + formatCharForMessage(offending),
            offendingStr,
            startLine,
            startCol);
    }

    // Consume the offending character so scanning can continue cleanly.
    advanceCursorOnly();
}

std::vector<Token> Lexer::tokenize() {
    initializeScanner();
    std::vector<Token> tokens;
    std::vector<StackFrame> stack;

    while (!atEOF()) {
        const int startLine = line_;
        const int startCol = column_;

        int state = STATE_START;
        std::string lexeme;
        stack.clear();
        stack.push_back({STATE_BAD, 0});
        posHistory_.clear();
        inputPos_ = cursor_;

        // Maximal-munch DFA simulation (Cooper & Torczon)
        while (state != STATE_ERROR && !atEOF()) {
            // Check Failed[state, inputPos + 1] before consuming to keep stack/cursor aligned.
            if (isFailed(state, inputPos_ + 1)) {
                break;
            }

            const char ch = nextChar();
            inputPos_ += 1;
            lexeme.push_back(ch);

            if (isAccepting(state)) {
                stack.clear();
            }
            stack.push_back({state, inputPos_});

            const int cat = charCat(ch);
            state = transitionTable_[state][cat];
        }

        // Unterminated block comment at EOF must not roll back to Q12 (DIVIDE).
        if (atEOF() && (state == Q_BLOCK0 || state == Q_BLOCK1)) {
            reportError(
                LexicalErrorType::UNTERMINATED_COMMENT,
                "Unterminated block comment",
                lexeme,
                startLine,
                startCol);
            break;
        }

        // Clean up to the last accepting state (maximal munch rollback).
        while (!isAccepting(state) && state != STATE_BAD) {
            setFailed(state, inputPos_);
            const StackFrame top = stack.back();
            stack.pop_back();
            state = top.state;
            inputPos_ = top.inputPos;
            if (state != STATE_BAD) {
                if (!lexeme.empty()) {
                    lexeme.pop_back();
                }
                rollBackChar();
            }
        }

        if (isAccepting(state)) {
            const StateAction& action = actionForState(state);
            if (action.kind == AcceptKind::TOKEN) {
                if (validateNumericLiteral(action.tokenType, lexeme, startLine, startCol)) {
                    tokens.push_back(Token{action.tokenType, lexeme, startLine, startCol});
                }
            }
            // SKIP_WHITESPACE and SKIP_COMMENT are intentionally not emitted.
        } else {
            handleLexicalFailure(startLine, startCol);
        }
    }

    tokens.push_back(Token{TokenType::END_OF_FILE, "", line_, column_});
    return tokens;
}

const std::vector<LexicalError>& Lexer::getErrors() const {
    return errors_;
}

bool Lexer::hasErrors() const {
    return !errors_.empty();
}

} // namespace minic

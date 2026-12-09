#include "../include/Lexer.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace minic;

namespace {

int g_checksRun = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checksRun;                                                           \
        if (!(cond)) {                                                           \
            std::cerr << "CHECK FAILED at line " << __LINE__ << ": " #cond "\n"; \
            std::exit(1);                                                        \
        }                                                                        \
    } while (0)

struct ExpectedToken {
    TokenType type;
    std::string lexeme;
    int line;
    int column;
};

void checkTokens(const std::string& source,
                 const std::vector<ExpectedToken>& expected,
                 std::size_t expectedErrorCount = 0) {
    Lexer lexer(source);
    std::vector<Token> tokens = lexer.tokenize();

    if (lexer.getErrors().size() != expectedErrorCount) {
        std::cerr << "Error count mismatch for source: [" << source << "]\n"
                  << "  Expected errors: " << expectedErrorCount
                  << ", got: " << lexer.getErrors().size() << "\n";
        for (const auto& err : lexer.getErrors()) {
            std::cerr << "    (" << err.line << ":" << err.column << ") "
                      << lexicalErrorTypeToString(err.type) << ": " << err.message << "\n";
        }
        std::exit(1);
    }

    CHECK(!tokens.empty());
    CHECK(tokens.back().type == TokenType::END_OF_FILE);

    if (tokens.size() - 1 != expected.size()) {
        std::cerr << "Token count mismatch for source: [" << source << "]\n"
                  << "  Expected: " << expected.size()
                  << ", got: " << (tokens.size() - 1) << "\n";
        for (std::size_t i = 0; i + 1 < tokens.size(); ++i) {
            std::cerr << "    [" << i << "] " << tokenTypeToString(tokens[i].type)
                      << " '" << tokens[i].lexeme << "' @"
                      << tokens[i].line << ":" << tokens[i].column << "\n";
        }
        std::exit(1);
    }

    for (std::size_t i = 0; i < expected.size(); ++i) {
        const Token& got = tokens[i];
        const ExpectedToken& exp = expected[i];
        if (got.type != exp.type || got.lexeme != exp.lexeme ||
            (exp.line > 0 && got.line != exp.line) ||
            (exp.column > 0 && got.column != exp.column)) {
            std::cerr << "Mismatch at token #" << i << " for source: [" << source << "]\n"
                      << "  Expected: " << tokenTypeToString(exp.type)
                      << " '" << exp.lexeme << "' @" << exp.line << ":" << exp.column << "\n"
                      << "  Got:      " << tokenTypeToString(got.type)
                      << " '" << got.lexeme << "' @" << got.line << ":" << got.column << "\n";
            std::exit(1);
        }
    }
}

void checkTokenTypesOnly(const std::string& source,
                         const std::vector<TokenType>& expectedTypes,
                         std::size_t expectedErrorCount = 0) {
    Lexer lexer(source);
    std::vector<Token> tokens = lexer.tokenize();
    CHECK(lexer.getErrors().size() == expectedErrorCount);
    CHECK(!tokens.empty() && tokens.back().type == TokenType::END_OF_FILE);
    CHECK(tokens.size() - 1 == expectedTypes.size());
    for (std::size_t i = 0; i < expectedTypes.size(); ++i) {
        CHECK(tokens[i].type == expectedTypes[i]);
    }
}

void testEssentialCasesFromSpec() {
    checkTokens("int x=10;", {
        {TokenType::INT, "int", 1, 1},
        {TokenType::IDENTIFIER, "x", 1, 5},
        {TokenType::ASSIGN, "=", 1, 6},
        {TokenType::INTEGER_LITERAL, "10", 1, 7},
        {TokenType::SEMICOLON, ";", 1, 9}
    });

    checkTokens("integer int2 int", {
        {TokenType::IDENTIFIER, "integer", 1, 1},
        {TokenType::IDENTIFIER, "int2", 1, 9},
        {TokenType::INT, "int", 1, 14}
    });

    checkTokens("a<=b && !false", {
        {TokenType::IDENTIFIER, "a", 1, 1},
        {TokenType::LESS_EQUAL, "<=", 1, 2},
        {TokenType::IDENTIFIER, "b", 1, 4},
        {TokenType::AND, "&&", 1, 6},
        {TokenType::NOT, "!", 1, 9},
        {TokenType::FALSE, "false", 1, 10}
    });

    checkTokens("x+++y", {
        {TokenType::IDENTIFIER, "x", 1, 1},
        {TokenType::INCREMENT, "++", 1, 2},
        {TokenType::PLUS, "+", 1, 4},
        {TokenType::IDENTIFIER, "y", 1, 5}
    });

    checkTokens("// comment", {});
    checkTokens("/* comment */", {});
    checkTokens("/**/", {});
    checkTokens("/* version 1.2 */", {});
    checkTokens("// version 1.2", {});
    checkTokens("// path/to/version 1.2", {});

    {
        Lexer lexer("/* not closed");
        auto tokens = lexer.tokenize();
        CHECK(tokens.size() == 1 && tokens[0].type == TokenType::END_OF_FILE);
        CHECK(lexer.hasErrors());
        CHECK(lexer.getErrors().size() == 1);
        CHECK(lexer.getErrors()[0].type == LexicalErrorType::UNTERMINATED_COMMENT);
        CHECK(lexer.getErrors()[0].line == 1 && lexer.getErrors()[0].column == 1);
    }

    {
        Lexer lexer("@x");
        auto tokens = lexer.tokenize();
        CHECK(tokens.size() == 2);
        CHECK(tokens[0].type == TokenType::IDENTIFIER && tokens[0].lexeme == "x");
        CHECK(tokens[0].line == 1 && tokens[0].column == 2);
        CHECK(tokens[1].type == TokenType::END_OF_FILE);
        CHECK(lexer.getErrors().size() == 1);
        CHECK(lexer.getErrors()[0].type == LexicalErrorType::ILLEGAL_CHARACTER);
        CHECK(lexer.getErrors()[0].line == 1 && lexer.getErrors()[0].column == 1);
    }

    {
        Lexer lexer("&");
        auto tokens = lexer.tokenize();
        CHECK(tokens.size() == 1 && tokens[0].type == TokenType::END_OF_FILE);
        CHECK(lexer.getErrors().size() == 1);
        CHECK(lexer.getErrors()[0].type == LexicalErrorType::UNKNOWN_TOKEN);
        CHECK(lexer.getErrors()[0].line == 1 && lexer.getErrors()[0].column == 1);
    }

    {
        Lexer lexer("|");
        auto tokens = lexer.tokenize();
        CHECK(tokens.size() == 1 && tokens[0].type == TokenType::END_OF_FILE);
        CHECK(lexer.getErrors().size() == 1);
        CHECK(lexer.getErrors()[0].type == LexicalErrorType::UNKNOWN_TOKEN);
        CHECK(lexer.getErrors()[0].line == 1 && lexer.getErrors()[0].column == 1);
    }

    checkTokens("123abc", {
        {TokenType::INTEGER_LITERAL, "123", 1, 1},
        {TokenType::IDENTIFIER, "abc", 1, 4}
    });

    checkTokens("12.5", {
        {TokenType::FLOAT_LITERAL, "12.5", 1, 1}
    });

    {
        Lexer lexer("12.");
        auto tokens = lexer.tokenize();
        CHECK(tokens.size() == 2);
        CHECK(tokens[0].type == TokenType::INTEGER_LITERAL && tokens[0].lexeme == "12");
        CHECK(tokens[1].type == TokenType::END_OF_FILE);
        CHECK(lexer.getErrors().size() == 1);
        CHECK(lexer.getErrors()[0].type == LexicalErrorType::INVALID_NUMBER);
        CHECK(lexer.getErrors()[0].line == 1 && lexer.getErrors()[0].column == 3);
    }

    {
        Lexer lexer(".5");
        auto tokens = lexer.tokenize();
        CHECK(tokens.size() == 2);
        CHECK(tokens[0].type == TokenType::INTEGER_LITERAL && tokens[0].lexeme == "5");
        CHECK(tokens[0].line == 1 && tokens[0].column == 2);
        CHECK(tokens[1].type == TokenType::END_OF_FILE);
        CHECK(lexer.getErrors().size() == 1);
        CHECK(lexer.getErrors()[0].type == LexicalErrorType::INVALID_NUMBER);
        CHECK(lexer.getErrors()[0].line == 1 && lexer.getErrors()[0].column == 1);
    }

    checkTokens("float32", {{TokenType::IDENTIFIER, "float32", 1, 1}});

    checkTokens("float x=12.5;", {
        {TokenType::FLOAT, "float", 1, 1},
        {TokenType::IDENTIFIER, "x", 1, 7},
        {TokenType::ASSIGN, "=", 1, 8},
        {TokenType::FLOAT_LITERAL, "12.5", 1, 9},
        {TokenType::SEMICOLON, ";", 1, 13}
    });

    checkTokens("break;", {
        {TokenType::BREAK, "break", 1, 1},
        {TokenType::SEMICOLON, ";", 1, 6}
    });

    checkTokens("continue;", {
        {TokenType::CONTINUE, "continue", 1, 1},
        {TokenType::SEMICOLON, ";", 1, 9}
    });

    checkTokens("breakfast continue1", {
        {TokenType::IDENTIFIER, "breakfast", 1, 1},
        {TokenType::IDENTIFIER, "continue1", 1, 11}
    });

    checkTokenTypesOnly("! not", {TokenType::NOT, TokenType::NOT});
    checkTokenTypesOnly("&& and", {TokenType::AND, TokenType::AND});
    checkTokenTypesOnly("|| or", {TokenType::OR, TokenType::OR});
}

void testAll43TokenTypesAndCaseSensitivity() {
    const std::string allTokens =
        "int float bool break continue void final if else while for return print true false "
        "_myVar1 42 3.14 + - * / % == != < > <= >= and && or || not ! = ++ -- ( ) { } [ ] ; ,";

    checkTokenTypesOnly(allTokens, {
        TokenType::INT, TokenType::FLOAT, TokenType::BOOL, TokenType::BREAK,
        TokenType::CONTINUE, TokenType::VOID, TokenType::FINAL, TokenType::IF,
        TokenType::ELSE, TokenType::WHILE, TokenType::FOR, TokenType::RETURN,
        TokenType::PRINT, TokenType::TRUE, TokenType::FALSE,
        TokenType::IDENTIFIER, TokenType::INTEGER_LITERAL, TokenType::FLOAT_LITERAL,
        TokenType::PLUS, TokenType::MINUS, TokenType::MULTIPLY, TokenType::DIVIDE, TokenType::MODULO,
        TokenType::EQUAL, TokenType::NOT_EQUAL, TokenType::LESS, TokenType::GREATER,
        TokenType::LESS_EQUAL, TokenType::GREATER_EQUAL,
        TokenType::AND, TokenType::AND, TokenType::OR, TokenType::OR, TokenType::NOT, TokenType::NOT,
        TokenType::ASSIGN, TokenType::INCREMENT, TokenType::DECREMENT,
        TokenType::LPAREN, TokenType::RPAREN, TokenType::LBRACE, TokenType::RBRACE,
        TokenType::LBRACKET, TokenType::RBRACKET, TokenType::SEMICOLON, TokenType::COMMA
    });

    checkTokenTypesOnly("Int FLOAT Bool Break Continue Void And Or Not True False", {
        TokenType::IDENTIFIER, TokenType::IDENTIFIER, TokenType::IDENTIFIER,
        TokenType::IDENTIFIER, TokenType::IDENTIFIER, TokenType::IDENTIFIER,
        TokenType::IDENTIFIER, TokenType::IDENTIFIER, TokenType::IDENTIFIER,
        TokenType::IDENTIFIER, TokenType::IDENTIFIER
    });

    checkTokenTypesOnly("and1 or_2 notx iffy for2 while_ break_ continue_", {
        TokenType::IDENTIFIER, TokenType::IDENTIFIER, TokenType::IDENTIFIER,
        TokenType::IDENTIFIER, TokenType::IDENTIFIER, TokenType::IDENTIFIER,
        TokenType::IDENTIFIER, TokenType::IDENTIFIER
    });
}

void testLineColumnAndComments() {
    checkTokens("int a;\r\nfloat b;\nbool c;\rbreak;", {
        {TokenType::INT, "int", 1, 1},
        {TokenType::IDENTIFIER, "a", 1, 5},
        {TokenType::SEMICOLON, ";", 1, 6},
        {TokenType::FLOAT, "float", 2, 1},
        {TokenType::IDENTIFIER, "b", 2, 7},
        {TokenType::SEMICOLON, ";", 2, 8},
        {TokenType::BOOL, "bool", 3, 1},
        {TokenType::IDENTIFIER, "c", 3, 6},
        {TokenType::SEMICOLON, ";", 3, 7},
        {TokenType::BREAK, "break", 4, 1},
        {TokenType::SEMICOLON, ";", 4, 6}
    });

    // Rollback across CRLF after incomplete float dot
    checkTokens("12.\r\n34", {
        {TokenType::INTEGER_LITERAL, "12", 1, 1},
        {TokenType::INTEGER_LITERAL, "34", 2, 1}
    }, 1);

    // UTF-8 inside single-line and multi-line comments
    checkTokens("int /* کامنت */ x = 1; // توضیح\r\ny = 2;", {
        {TokenType::INT, "int", 1, 1},
        {TokenType::IDENTIFIER, "x", 1, 22},
        {TokenType::ASSIGN, "=", 1, 24},
        {TokenType::INTEGER_LITERAL, "1", 1, 26},
        {TokenType::SEMICOLON, ";", 1, 27},
        {TokenType::IDENTIFIER, "y", 2, 1},
        {TokenType::ASSIGN, "=", 2, 3},
        {TokenType::INTEGER_LITERAL, "2", 2, 5},
        {TokenType::SEMICOLON, ";", 2, 6}
    });

    checkTokens("int /* outer /* inner */ x = 1; // trailing\r\ny = 2; /***/ z;", {
        {TokenType::INT, "int", 1, 1},
        {TokenType::IDENTIFIER, "x", 1, 26},
        {TokenType::ASSIGN, "=", 1, 28},
        {TokenType::INTEGER_LITERAL, "1", 1, 30},
        {TokenType::SEMICOLON, ";", 1, 31},
        {TokenType::IDENTIFIER, "y", 2, 1},
        {TokenType::ASSIGN, "=", 2, 3},
        {TokenType::INTEGER_LITERAL, "2", 2, 5},
        {TokenType::SEMICOLON, ";", 2, 6},
        {TokenType::IDENTIFIER, "z", 2, 14},
        {TokenType::SEMICOLON, ";", 2, 15}
    });

    checkTokens("/* line 1\r\n * line 2\n */\nint ok;", {
        {TokenType::INT, "int", 4, 1},
        {TokenType::IDENTIFIER, "ok", 4, 5},
        {TokenType::SEMICOLON, ";", 4, 7}
    });

    for (const std::string& badComment : {"int a;\n  /* unclosed *", "int a;\n  /*/"}) {
        Lexer lexer(badComment);
        auto tokens = lexer.tokenize();
        CHECK(tokens.size() == 4);
        CHECK(lexer.getErrors().size() == 1);
        CHECK(lexer.getErrors()[0].type == LexicalErrorType::UNTERMINATED_COMMENT);
        CHECK(lexer.getErrors()[0].line == 2 && lexer.getErrors()[0].column == 3);
    }
}

void testErrorsAndNumericValidation() {
    checkTokens("1.2e3", {
        {TokenType::FLOAT_LITERAL, "1.2", 1, 1},
        {TokenType::IDENTIFIER, "e3", 1, 4}
    });

    {
        Lexer lexer("12.3.4");
        auto tokens = lexer.tokenize();
        CHECK(tokens.size() == 3);
        CHECK(tokens[0].type == TokenType::FLOAT_LITERAL && tokens[0].lexeme == "12.3");
        CHECK(tokens[1].type == TokenType::INTEGER_LITERAL && tokens[1].lexeme == "4");
        CHECK(tokens[2].type == TokenType::END_OF_FILE);
        CHECK(lexer.getErrors().size() == 1);
        CHECK(lexer.getErrors()[0].type == LexicalErrorType::INVALID_NUMBER);
        CHECK(lexer.getErrors()[0].line == 1 && lexer.getErrors()[0].column == 5);
    }

    checkTokens("2147483647 0.0", {
        {TokenType::INTEGER_LITERAL, "2147483647", 1, 1},
        {TokenType::FLOAT_LITERAL, "0.0", 1, 12}
    });

    {
        Lexer lexer("2147483648 99999999999999999999 9999999999999999999999999999999999999999.0");
        auto tokens = lexer.tokenize();
        CHECK(tokens.size() == 1 && tokens[0].type == TokenType::END_OF_FILE);
        CHECK(lexer.getErrors().size() == 3);
        for (const auto& err : lexer.getErrors()) {
            CHECK(err.type == LexicalErrorType::INVALID_NUMBER);
        }
    }

    {
        Lexer lexer("int a = @;\n&x | y;\n12. + .5 /* open");
        auto tokens = lexer.tokenize();
        CHECK(lexer.getErrors().size() == 6);
        CHECK(lexer.getErrors()[0].type == LexicalErrorType::ILLEGAL_CHARACTER);
        CHECK(lexer.getErrors()[0].line == 1 && lexer.getErrors()[0].column == 9);
        CHECK(lexer.getErrors()[1].type == LexicalErrorType::UNKNOWN_TOKEN);
        CHECK(lexer.getErrors()[1].line == 2 && lexer.getErrors()[1].column == 1);
        CHECK(lexer.getErrors()[2].type == LexicalErrorType::UNKNOWN_TOKEN);
        CHECK(lexer.getErrors()[2].line == 2 && lexer.getErrors()[2].column == 4);
        CHECK(lexer.getErrors()[3].type == LexicalErrorType::INVALID_NUMBER);
        CHECK(lexer.getErrors()[3].line == 3 && lexer.getErrors()[3].column == 3);
        CHECK(lexer.getErrors()[4].type == LexicalErrorType::INVALID_NUMBER);
        CHECK(lexer.getErrors()[4].line == 3 && lexer.getErrors()[4].column == 7);
        CHECK(lexer.getErrors()[5].type == LexicalErrorType::UNTERMINATED_COMMENT);
        CHECK(lexer.getErrors()[5].line == 3 && lexer.getErrors()[5].column == 10);

        std::vector<TokenType> expected = {
            TokenType::INT, TokenType::IDENTIFIER, TokenType::ASSIGN, TokenType::SEMICOLON,
            TokenType::IDENTIFIER, TokenType::IDENTIFIER, TokenType::SEMICOLON,
            TokenType::INTEGER_LITERAL, TokenType::PLUS, TokenType::INTEGER_LITERAL
        };
        CHECK(tokens.size() - 1 == expected.size());
        for (std::size_t i = 0; i < expected.size(); ++i) {
            CHECK(tokens[i].type == expected[i]);
        }
    }
}

void testCharClassesAndIdempotence() {
    // Verify all 256 byte values map to a valid class [0, 43]
    for (int b = 0; b < 256; ++b) {
        int cls = Lexer::charCat(static_cast<char>(static_cast<unsigned char>(b)));
        CHECK(cls >= 0 && cls < Lexer::NUM_CLASSES);
    }

    // Embedded NUL byte outside comments should be treated as illegal character, not EOF
    std::string withNul("a\0b", 3);
    checkTokens(withNul, {
        {TokenType::IDENTIFIER, "a", 1, 1},
        {TokenType::IDENTIFIER, "b", 1, 3}
    }, 1);

    checkTokens("", {});
    checkTokens("   \t\r\n  ", {});

    Lexer lexer("int x = 5;");
    auto first = lexer.tokenize();
    auto second = lexer.tokenize();
    CHECK(first.size() == second.size());
    for (std::size_t i = 0; i < first.size(); ++i) {
        CHECK(first[i].type == second[i].type);
        CHECK(first[i].lexeme == second[i].lexeme);
        CHECK(first[i].line == second[i].line);
        CHECK(first[i].column == second[i].column);
    }
}

} // namespace

int main() {
    testEssentialCasesFromSpec();
    testAll43TokenTypesAndCaseSensitivity();
    testLineColumnAndComments();
    testErrorsAndNumericValidation();
    testCharClassesAndIdempotence();

    std::cout << "All MiniC Lexer tests passed (" << g_checksRun << " assertions)!\n";
    return 0;
}

#ifndef MINIC_PARSER_H
#define MINIC_PARSER_H

#include "AST.h"
#include "token.h"

#include <cstddef>
#include <string>
#include <vector>

namespace minic {

/**
 * @brief Detailed record of a syntactic error detected during parsing.
 */
struct SyntaxError {
    std::string type;
    std::string message;
    std::string lexeme;
    int line;
    int column;
};

/**
 * @brief LL(1) Recursive Descent Parser for MiniC.
 *
 * Parses a token stream into an AST (using AST.h / AST.cpp helpers) and
 * employs panic-mode synchronization to detect and report multiple syntax
 * errors in a single pass.
 */
class Parser {
public:
    /**
     * @brief Constructs a Parser over the given token stream.
     */
    explicit Parser(std::vector<Token> tokens);

    /**
     * @brief Parses the token stream starting from Program.
     *
     * @return Root Program ASTNode* if parsing succeeds without syntax errors;
     *         otherwise frees any partial AST and returns nullptr (errors are
     *         available via getErrors()).
     */
    ASTNode* parse();

    /**
     * @brief Returns all syntax errors recorded during the last parse() call.
     */
    const std::vector<SyntaxError>& getErrors() const;

    /**
     * @brief Returns true if any syntax errors occurred during parsing.
     */
    bool hasErrors() const;

private:
    // Token navigation helpers
    const Token& peek() const;
    const Token& previous() const;
    bool isAtEnd() const;
    bool check(TokenType type) const;
    const Token& advance();
    bool match(TokenType type);
    bool expect(TokenType type, const std::string& message);

    // FIRST set predicates matching Parser.md LL(1) specification
    static bool isValueType(TokenType type);
    static bool isTopDeclStart(TokenType type);
    static bool isExprStart(TokenType type);
    static bool isSimpleStmtStart(TokenType type);
    static bool isStatementStart(TokenType type);
    static bool isBlockItemStart(TokenType type);
    static bool isForInitStart(TokenType type);

    // Error reporting and panic-mode synchronization
    void reportError(const Token& token, const std::string& message);
    void synchronizeTopLevel();
    void synchronizeBlock();
    void synchronizeAfterStatementError();

    // Nonterminal recursive-descent routines
    ASTNode* parseProgram();
    ASTNode* parseTopDecl();
    ASTNode* parseVarDecl(bool expectSemicolon);
    ASTNode* parseVarDeclWithHeader(ASTNode* typeNode, const Token& idTok, bool expectSemicolon);
    ASTNode* parseConstDecl();
    ASTNode* parseFunctionDecl(ASTNode* returnTypeNode, const Token& nameTok);
    ASTNode* parseValueType();
    ASTNode* parseParamList();
    ASTNode* parseParam();
    ASTNode* parseInitList();
    ASTNode* parseBlock();
    ASTNode* parseBlockItem();
    ASTNode* parseStatement();
    ASTNode* parseSimpleStmt();
    ASTNode* parseExprStmt();
    ASTNode* parsePrintStmt();
    ASTNode* parseReturnStmt();
    ASTNode* parseBreakStmt();
    ASTNode* parseContinueStmt();
    ASTNode* parseIfStmt();
    ASTNode* parseIfBody();
    ASTNode* parseWhileStmt();
    ASTNode* parseForStmt();
    ASTNode* parseForInit();

    // Expression hierarchy
    template <typename NextFn, typename PredFn>
    ASTNode* parseBinaryLevel(NextFn nextLevel, PredFn isOp);
    ASTNode* parseExpr();
    ASTNode* parseAssignExpr();
    ASTNode* parseOrExpr();
    ASTNode* parseAndExpr();
    ASTNode* parseEqExpr();
    ASTNode* parseRelExpr();
    ASTNode* parseAddExpr();
    ASTNode* parseMulExpr();
    ASTNode* parseUnaryExpr();
    ASTNode* parsePostfixExpr();
    ASTNode* parsePrimary();
    ASTNode* parseLValue();
    void parseArgList(ASTNode* callNode);

    std::vector<Token> tokens_;
    std::size_t current_;
    std::vector<SyntaxError> errors_;
};

} // namespace minic

#endif // MINIC_PARSER_H

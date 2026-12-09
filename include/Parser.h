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

    // FIRST-set predicates used to select alternatives in the grammar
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
    void synchronizeFunctionHeader();

    // Program and declarations
    ASTNode* parseProgram();
    void parseTopDeclList(ASTNode* program);
    ASTNode* parseTopDecl();
    ASTNode* parseTopDeclTail(ASTNode* typeNode, const Token& idTok);
    ASTNode* parseValueType();

    ASTNode* parseVarDecl();
    ASTNode* parseVarDeclNoSemi();
    void parseVarTail(ASTNode* decl, ASTNode* typeNode);
    void parseOptArrayInit(ASTNode* decl);
    void parseOptScalarInit(ASTNode* decl);
    ASTNode* parseConstDecl();
    ASTNode* parseFunctionDecl(ASTNode* returnTypeNode, const Token& nameTok);

    // Parameters and array initializers
    ASTNode* parseOptParamList(const Token& lparenTok);
    ASTNode* parseParamList();
    void parseParamListTail(ASTNode* list);
    ASTNode* parseParam();
    ASTNode* parseInitList();
    void parseInitListTail(ASTNode* list);

    // Blocks and statements
    ASTNode* parseBlock();
    void parseBlockItemList(ASTNode* block);
    ASTNode* parseBlockItem();
    ASTNode* parseStatement();
    ASTNode* parseSimpleStmt();
    ASTNode* parseExprStmt();
    ASTNode* parsePrintStmt();
    ASTNode* parseReturnStmt();
    ASTNode* parseOptExpr();
    ASTNode* parseBreakStmt();
    ASTNode* parseContinueStmt();
    ASTNode* parseIfStmt();
    ASTNode* parseIfBody();
    void parseOptElse(ASTNode* ifStmt);
    ASTNode* parseWhileStmt();
    ASTNode* parseForStmt();
    ASTNode* parseOptForInit();
    ASTNode* parseForInit();

    // Expressions: one routine for each expression nonterminal
    ASTNode* parseExpr();
    ASTNode* parseAssignExpr();
    ASTNode* parseOptAssign(ASTNode* lhs);

    ASTNode* parseOrExpr();
    ASTNode* parseOrTail(ASTNode* left);
    ASTNode* parseAndExpr();
    ASTNode* parseAndTail(ASTNode* left);
    ASTNode* parseEqExpr();
    ASTNode* parseEqTail(ASTNode* left);
    ASTNode* parseRelExpr();
    ASTNode* parseRelTail(ASTNode* left);
    ASTNode* parseAddExpr();
    ASTNode* parseAddTail(ASTNode* left);
    ASTNode* parseMulExpr();
    ASTNode* parseMulTail(ASTNode* left);

    ASTNode* parseUnaryExpr();
    ASTNode* parsePostfixExpr();
    ASTNode* parsePostfixTail(ASTNode* expr);
    ASTNode* parsePrimary();
    ASTNode* parseIdentifierSuffix(const Token& idTok);

    void parseOptArgList(ASTNode* callNode);
    void parseArgList(ASTNode* callNode);
    void parseArgListTail(ASTNode* callNode);

    ASTNode* parseLValue();
    ASTNode* parseOptIndex(const Token& idTok);

    std::vector<Token> tokens_;
    std::size_t current_;
    std::vector<SyntaxError> errors_;
};

} // namespace minic

#endif // MINIC_PARSER_H

#ifndef MINIC_SEMANTIC_ANALYZER_H
#define MINIC_SEMANTIC_ANALYZER_H

#include "AST.h"
#include "SemanticError.h"
#include "SymbolTable.h"

#include <string>
#include <vector>

namespace minic {

/**
 * @brief Performs scope resolution, symbol table construction, and type checking on a MiniC AST.
 *
 * Traverses the AST produced by Parser, validates scoping and type rules,
 * records semantic errors, and populates ASTNode::dataType on every node to
 * produce an Annotated AST for Phase 2.
 */
class SemanticAnalyzer {
public:
    SemanticAnalyzer();

    /**
     * @brief Runs semantic analysis on the AST rooted at root.
     *
     * Annotates ASTNode::dataType in-place.
     * @return true if the program is semantically valid (no errors recorded);
     *         false otherwise.
     */
    bool analyze(ASTNode* root);

    /**
     * @brief Returns all semantic errors recorded during the last analyze() run.
     */
    const std::vector<SemanticError>& getErrors() const;

    /**
     * @brief Returns true if any semantic errors were detected.
     */
    bool hasErrors() const;

    /**
     * @brief Returns the SymbolTable (global scope remains active after analysis).
     */
    const SymbolTable& getSymbolTable() const;

    /**
     * @brief Returns an ordered log of all symbols declared across all scopes during analysis.
     */
    const std::vector<Symbol>& getDeclaredSymbols() const;

private:
    // Type helpers
    static DataType parseTypeString(const std::string& typeName);
    static bool isNumeric(DataType type);
    static bool isAssignable(DataType target, DataType value);
    static std::string extractSimpleConstantText(const ASTNode* expr);

    // AST traversal routines
    void analyzeProgram(ASTNode* program);
    void analyzeTopDecl(ASTNode* decl);
    void analyzeVarDecl(ASTNode* decl);
    void analyzeConstDecl(ASTNode* decl);
    void analyzeFunctionDecl(ASTNode* decl);
    void analyzeBlock(ASTNode* block, bool createNewScope);
    void analyzeStatementOrDecl(ASTNode* node);

    void analyzeIfStmt(ASTNode* stmt);
    void analyzeWhileStmt(ASTNode* stmt);
    void analyzeForStmt(ASTNode* stmt);
    void analyzeReturnStmt(ASTNode* stmt);
    void analyzePrintStmt(ASTNode* stmt);
    void analyzeBreakOrContinue(ASTNode* stmt, const char* keyword);

    DataType analyzeExpr(ASTNode* expr);
    DataType analyzeAssign(ASTNode* assignNode);
    DataType analyzeLValueTarget(ASTNode* target, bool requireModifiable);
    DataType analyzeBinaryExpr(ASTNode* expr);
    DataType analyzeUnaryExpr(ASTNode* expr);
    DataType analyzePostfixExpr(ASTNode* expr);
    DataType analyzeLiteral(ASTNode* literal);
    DataType analyzeIdentifierExpr(ASTNode* idNode);
    DataType analyzeCallExpr(ASTNode* callNode);
    DataType analyzeArrayAccessExpr(ASTNode* accessNode);

    void declareSymbol(const Symbol& symbol, const ASTNode* node);
    void reportError(SemanticErrorType type,
                     const std::string& message,
                     const ASTNode* node);

    SymbolTable symbolTable_;
    std::vector<Symbol> declaredSymbols_;
    std::vector<SemanticError> errors_;

    bool inFunction_;
    DataType currentReturnType_;
    std::string currentFunctionName_;
    bool currentFunctionHasReturn_;
    int loopDepth_;
};

} // namespace minic

#endif // MINIC_SEMANTIC_ANALYZER_H

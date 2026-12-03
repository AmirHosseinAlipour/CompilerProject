#ifndef MINIC_AST_H
#define MINIC_AST_H

#include <iosfwd>
#include <string>
#include <vector>

namespace minic {

/**
 * @brief Semantic data types populated during semantic analysis (Phase 1).
 */
enum class DataType {
    INT,
    BOOL,
    FLOAT,
    VOID,
    UNKNOWN
};

/**
 * @brief AST node categories for the MiniC language.
 */
enum class NodeType {
    Program,
    VarDecl,
    ConstDecl,
    FunctionDecl,
    Block,
    AssignStmt,
    IfStmt,
    WhileStmt,
    ForStmt,
    ReturnStmt,
    PrintStmt,
    BreakStmt,
    ContinueStmt,
    ExprStmt,
    BinaryExpr,
    UnaryExpr,
    PostfixExpr,
    Literal,
    Identifier,
    CallExpr,
    ArrayAccess,
    ParamList,
    Param,
    Type,
    InitList,
    Empty
};

/**
 * @brief Uniform n-ary Abstract Syntax Tree node.
 */
struct ASTNode {
    NodeType type;
    std::string lexeme;
    std::vector<ASTNode*> children;
    int line;
    int column;
    DataType dataType;
};

/**
 * @brief Allocates and initializes a new ASTNode.
 */
ASTNode* createASTNode(NodeType type,
                       const std::string& lexeme = "",
                       int line = 0,
                       int column = 0,
                       DataType dataType = DataType::UNKNOWN);

/**
 * @brief Attaches a non-null child node to parent->children.
 */
void addASTChild(ASTNode* parent, ASTNode* child);

/**
 * @brief Prints the AST recursively in a human-readable indented tree format.
 */
void printAST(const ASTNode* node, std::ostream& out, int indent = 0);

/**
 * @brief Convenience overload printing the AST to std::cout.
 */
void printAST(const ASTNode* node);

/**
 * @brief Recursively frees the AST rooted at node. Safe on nullptr.
 */
void deleteAST(ASTNode* node);

/**
 * @brief Converts a NodeType enum value to its string representation.
 */
const char* nodeTypeToString(NodeType type);

/**
 * @brief Converts a DataType enum value to its string representation.
 */
const char* dataTypeToString(DataType dataType);

} // namespace minic

#endif // MINIC_AST_H

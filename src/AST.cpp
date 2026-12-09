#include "../include/AST.h"

#include <iostream>

namespace minic {

ASTNode* createASTNode(NodeType type,
                       const std::string& lexeme,
                       int line,
                       int column,
                       DataType dataType) {
    ASTNode* node = new ASTNode{type, lexeme, {}, line, column, dataType};
    return node;
}

void addASTChild(ASTNode* parent, ASTNode* child) {
    if (parent != nullptr && child != nullptr) {
        parent->children.push_back(child);
    }
}

void printAST(const ASTNode* node, std::ostream& out, int indent) {
    if (node == nullptr) {
        return;
    }

    for (int i = 0; i < indent; ++i) {
        out << "  ";
    }

    out << nodeTypeToString(node->type);
    if (!node->lexeme.empty()) {
        out << " \"" << node->lexeme << "\"";
    }
    out << " [" << node->line << ":" << node->column << "]"
        << " (type: " << dataTypeToString(node->dataType) << ")\n";

    for (const ASTNode* child : node->children) {
        printAST(child, out, indent + 1);
    }
}

void printAST(const ASTNode* node) {
    printAST(node, std::cout, 0);
}

void deleteAST(ASTNode* node) {
    if (node == nullptr) {
        return;
    }
    for (ASTNode* child : node->children) {
        deleteAST(child);
    }
    node->children.clear();
    delete node;
}

const char* nodeTypeToString(NodeType type) {
    switch (type) {
        case NodeType::Program:      return "Program";
        case NodeType::VarDecl:      return "VarDecl";
        case NodeType::ConstDecl:    return "ConstDecl";
        case NodeType::FunctionDecl: return "FunctionDecl";
        case NodeType::Block:        return "Block";
        case NodeType::AssignStmt:   return "AssignStmt";
        case NodeType::IfStmt:       return "IfStmt";
        case NodeType::WhileStmt:    return "WhileStmt";
        case NodeType::ForStmt:      return "ForStmt";
        case NodeType::ReturnStmt:   return "ReturnStmt";
        case NodeType::PrintStmt:    return "PrintStmt";
        case NodeType::BreakStmt:    return "BreakStmt";
        case NodeType::ContinueStmt: return "ContinueStmt";
        case NodeType::ExprStmt:     return "ExprStmt";
        case NodeType::BinaryExpr:   return "BinaryExpr";
        case NodeType::UnaryExpr:    return "UnaryExpr";
        case NodeType::PostfixExpr:  return "PostfixExpr";
        case NodeType::Literal:      return "Literal";
        case NodeType::Identifier:   return "Identifier";
        case NodeType::CallExpr:     return "CallExpr";
        case NodeType::ArrayAccess:  return "ArrayAccess";
        case NodeType::ParamList:    return "ParamList";
        case NodeType::Param:        return "Param";
        case NodeType::Type:         return "Type";
        case NodeType::InitList:     return "InitList";
        case NodeType::Empty:        return "Empty";
    }
    return "Unknown";
}

const char* dataTypeToString(DataType dataType) {
    switch (dataType) {
        case DataType::INT:     return "INT";
        case DataType::BOOL:    return "BOOL";
        case DataType::FLOAT:   return "FLOAT";
        case DataType::VOID:    return "VOID";
        case DataType::UNKNOWN: return "UNKNOWN";
    }
    return "UNKNOWN";
}

} // namespace minic

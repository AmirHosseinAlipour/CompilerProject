#include "../include/SemanticAnalyzer.h"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace minic {

namespace {

bool parsePositiveInt32(const std::string& text, int& outValue) {
    if (text.empty()) {
        return false;
    }
    unsigned long long value = 0;
    const unsigned long long maxInt =
        static_cast<unsigned long long>(std::numeric_limits<std::int32_t>::max());
    for (char ch : text) {
        if (ch < '0' || ch > '9') {
            return false;
        }
        const unsigned long long digit = static_cast<unsigned long long>(ch - '0');
        if (value > (maxInt - digit) / 10ULL) {
            return false;
        }
        value = value * 10ULL + digit;
    }
    if (value == 0ULL) {
        return false;
    }
    outValue = static_cast<int>(value);
    return true;
}

} // namespace

SemanticAnalyzer::SemanticAnalyzer()
    : inFunction_(false),
      currentReturnType_(DataType::UNKNOWN),
      currentFunctionHasReturn_(false),
      loopDepth_(0) {}

bool SemanticAnalyzer::analyze(ASTNode* root) {
    symbolTable_.reset();
    declaredSymbols_.clear();
    errors_.clear();
    inFunction_ = false;
    currentReturnType_ = DataType::UNKNOWN;
    currentFunctionName_.clear();
    currentFunctionHasReturn_ = false;
    loopDepth_ = 0;

    if (root == nullptr) {
        return false;
    }

    if (root->type == NodeType::Program) {
        analyzeProgram(root);
    } else {
        analyzeStatementOrDecl(root);
    }

    return !hasErrors();
}

const std::vector<SemanticError>& SemanticAnalyzer::getErrors() const {
    return errors_;
}

bool SemanticAnalyzer::hasErrors() const {
    return !errors_.empty();
}

const SymbolTable& SemanticAnalyzer::getSymbolTable() const {
    return symbolTable_;
}

const std::vector<Symbol>& SemanticAnalyzer::getDeclaredSymbols() const {
    return declaredSymbols_;
}

DataType SemanticAnalyzer::parseTypeString(const std::string& typeName) {
    if (typeName == "int") return DataType::INT;
    if (typeName == "bool") return DataType::BOOL;
    if (typeName == "float") return DataType::FLOAT;
    if (typeName == "void") return DataType::VOID;
    return DataType::UNKNOWN;
}

bool SemanticAnalyzer::isNumeric(DataType type) {
    return type == DataType::INT || type == DataType::FLOAT;
}

bool SemanticAnalyzer::isAssignable(DataType target, DataType value) {
    if (target == DataType::UNKNOWN || value == DataType::UNKNOWN) {
        return true; // Suppress cascade errors from already-failed subexpressions
    }
    if (target == DataType::VOID || value == DataType::VOID) {
        return false;
    }
    if (target == value) {
        return true;
    }
    // Safe numeric promotion: int -> float is allowed; narrowing float -> int is disallowed.
    return target == DataType::FLOAT && value == DataType::INT;
}

std::string SemanticAnalyzer::extractSimpleConstantText(const ASTNode* expr) {
    if (expr == nullptr) {
        return "";
    }
    if (expr->type == NodeType::Literal) {
        return expr->lexeme;
    }
    if (expr->type == NodeType::UnaryExpr &&
        (expr->lexeme == "-" || expr->lexeme == "+" || expr->lexeme == "not" || expr->lexeme == "!") &&
        expr->children.size() == 1 &&
        expr->children[0]->type == NodeType::Literal) {
        return expr->lexeme + expr->children[0]->lexeme;
    }
    return "";
}

void SemanticAnalyzer::reportError(SemanticErrorType type,
                                   const std::string& message,
                                   const ASTNode* node) {
    const std::string lexeme = (node != nullptr) ? node->lexeme : "";
    const int line = (node != nullptr) ? node->line : 0;
    const int column = (node != nullptr) ? node->column : 0;
    errors_.push_back(SemanticError{type, message, lexeme, line, column});
}

void SemanticAnalyzer::declareSymbol(const Symbol& symbol, const ASTNode* node) {
    Symbol copy = symbol;
    copy.scopeLevel = symbolTable_.currentScopeLevel();
    if (!symbolTable_.declare(copy)) {
        reportError(
            SemanticErrorType::REDECLARATION,
            "Redeclaration of '" + symbol.name + "' in the same scope",
            node);
        return;
    }
    declaredSymbols_.push_back(copy);
}

void SemanticAnalyzer::analyzeProgram(ASTNode* program) {
    program->dataType = DataType::VOID;
    for (ASTNode* decl : program->children) {
        analyzeTopDecl(decl);
    }
}

void SemanticAnalyzer::analyzeTopDecl(ASTNode* decl) {
    if (decl == nullptr) {
        return;
    }
    switch (decl->type) {
        case NodeType::VarDecl:
            analyzeVarDecl(decl);
            break;
        case NodeType::ConstDecl:
            analyzeConstDecl(decl);
            break;
        case NodeType::FunctionDecl:
            analyzeFunctionDecl(decl);
            break;
        default:
            analyzeStatementOrDecl(decl);
            break;
    }
}

void SemanticAnalyzer::analyzeVarDecl(ASTNode* decl) {
    if (decl->children.empty()) {
        return;
    }

    ASTNode* typeNode = decl->children[0];
    const DataType declType = parseTypeString(typeNode->lexeme);
    typeNode->dataType = declType;
    decl->dataType = declType;

    const bool isArray = !typeNode->children.empty();
    int arraySize = 0;

    if (isArray) {
        ASTNode* sizeNode = typeNode->children[0];
        sizeNode->dataType = DataType::INT;
        if (!parsePositiveInt32(sizeNode->lexeme, arraySize)) {
            reportError(
                SemanticErrorType::INVALID_ARRAY_ACCESS,
                "Array '" + decl->lexeme + "' size must be a positive 32-bit integer",
                sizeNode);
        }
    }

    std::string initText;
    bool hasInit = false;

    if (decl->children.size() >= 2) {
        ASTNode* initNode = decl->children[1];
        if (isArray && initNode->type == NodeType::InitList) {
            initNode->dataType = declType;
            if (arraySize > 0 && static_cast<int>(initNode->children.size()) > arraySize) {
                reportError(
                    SemanticErrorType::INVALID_ARRAY_ACCESS,
                    "Too many initializers for array '" + decl->lexeme + "' of size " +
                        std::to_string(arraySize),
                    initNode);
            }
            for (ASTNode* elem : initNode->children) {
                const DataType elemType = analyzeExpr(elem);
                if (elemType != DataType::UNKNOWN && !isAssignable(declType, elemType)) {
                    reportError(
                        SemanticErrorType::TYPE_MISMATCH,
                        std::string("Array initializer element of type '") +
                            dataTypeToString(elemType) + "' cannot be assigned to '" +
                            dataTypeToString(declType) + "'",
                        elem);
                }
            }
        } else {
            // Evaluate initializer BEFORE declaring the variable so self-reference (e.g. int x = x;) fails.
            const DataType initType = analyzeExpr(initNode);
            if (!isAssignable(declType, initType)) {
                reportError(
                    SemanticErrorType::TYPE_MISMATCH,
                    std::string("Cannot initialize variable '") + decl->lexeme +
                        "' of type '" + dataTypeToString(declType) +
                        "' with expression of type '" + dataTypeToString(initType) + "'",
                    initNode);
            }
            initText = extractSimpleConstantText(initNode);
            hasInit = !initText.empty();
        }
    }

    Symbol sym;
    sym.name = decl->lexeme;
    sym.dataType = declType;
    sym.kind = SymbolKind::VARIABLE;
    sym.line = decl->line;
    sym.column = decl->column;
    sym.isConst = false;
    sym.isArray = isArray;
    sym.arraySize = arraySize;
    sym.hasInitialValue = hasInit;
    sym.initialValue = initText;

    declareSymbol(sym, decl);
}

void SemanticAnalyzer::analyzeConstDecl(ASTNode* decl) {
    if (decl->children.size() < 2) {
        return;
    }

    ASTNode* typeNode = decl->children[0];
    ASTNode* initExpr = decl->children[1];
    const DataType declType = parseTypeString(typeNode->lexeme);
    typeNode->dataType = declType;
    decl->dataType = declType;

    const DataType initType = analyzeExpr(initExpr);
    if (!isAssignable(declType, initType)) {
        reportError(
            SemanticErrorType::TYPE_MISMATCH,
            std::string("Cannot initialize 'final' constant '") + decl->lexeme +
                "' of type '" + dataTypeToString(declType) +
                "' with expression of type '" + dataTypeToString(initType) + "'",
            initExpr);
    }

    Symbol sym;
    sym.name = decl->lexeme;
    sym.dataType = declType;
    sym.kind = SymbolKind::CONSTANT;
    sym.line = decl->line;
    sym.column = decl->column;
    sym.isConst = true;
    sym.isArray = false;
    sym.initialValue = extractSimpleConstantText(initExpr);
    sym.hasInitialValue = !sym.initialValue.empty();

    declareSymbol(sym, decl);
}

void SemanticAnalyzer::analyzeFunctionDecl(ASTNode* decl) {
    if (decl->children.size() < 3) {
        return;
    }

    ASTNode* retTypeNode = decl->children[0];
    ASTNode* paramListNode = decl->children[1];
    ASTNode* bodyNode = decl->children[2];

    const DataType retType = parseTypeString(retTypeNode->lexeme);
    retTypeNode->dataType = retType;
    decl->dataType = retType;
    paramListNode->dataType = DataType::VOID;

    std::vector<DataType> paramTypes;
    paramTypes.reserve(paramListNode->children.size());
    for (ASTNode* param : paramListNode->children) {
        if (param == nullptr || param->children.empty()) {
            continue;
        }
        const DataType pType = parseTypeString(param->children[0]->lexeme);
        param->children[0]->dataType = pType;
        param->dataType = pType;
        paramTypes.push_back(pType);
    }

    // Declare function in global scope BEFORE checking body so direct recursion is valid.
    Symbol funcSym;
    funcSym.name = decl->lexeme;
    funcSym.dataType = retType;
    funcSym.kind = SymbolKind::FUNCTION;
    funcSym.line = decl->line;
    funcSym.column = decl->column;
    funcSym.paramTypes = paramTypes;
    declareSymbol(funcSym, decl);

    // Enter function scope and declare parameters.
    symbolTable_.enterScope();
    for (ASTNode* param : paramListNode->children) {
        if (param == nullptr) {
            continue;
        }
        Symbol pSym;
        pSym.name = param->lexeme;
        pSym.dataType = param->dataType;
        pSym.kind = SymbolKind::PARAMETER;
        pSym.line = param->line;
        pSym.column = param->column;
        declareSymbol(pSym, param);
    }

    const bool prevInFunc = inFunction_;
    const DataType prevRetType = currentReturnType_;
    const std::string prevFuncName = currentFunctionName_;
    const bool prevHasReturn = currentFunctionHasReturn_;

    inFunction_ = true;
    currentReturnType_ = retType;
    currentFunctionName_ = decl->lexeme;
    currentFunctionHasReturn_ = false;

    // Function body shares the parameter scope; nested blocks inside push child scopes.
    analyzeBlock(bodyNode, false);

    if (retType != DataType::VOID && !currentFunctionHasReturn_) {
        reportError(
            SemanticErrorType::INVALID_RETURN,
            "Non-void function '" + decl->lexeme + "' must return a value",
            decl);
    }

    inFunction_ = prevInFunc;
    currentReturnType_ = prevRetType;
    currentFunctionName_ = prevFuncName;
    currentFunctionHasReturn_ = prevHasReturn;

    symbolTable_.exitScope();
}

void SemanticAnalyzer::analyzeBlock(ASTNode* block, bool createNewScope) {
    if (block == nullptr) {
        return;
    }
    block->dataType = DataType::VOID;

    if (createNewScope) {
        symbolTable_.enterScope();
    }

    for (ASTNode* item : block->children) {
        analyzeStatementOrDecl(item);
    }

    if (createNewScope) {
        symbolTable_.exitScope();
    }
}

void SemanticAnalyzer::analyzeStatementOrDecl(ASTNode* node) {
    if (node == nullptr) {
        return;
    }

    switch (node->type) {
        case NodeType::VarDecl:
            analyzeVarDecl(node);
            break;
        case NodeType::ConstDecl:
            analyzeConstDecl(node);
            break;
        case NodeType::Block:
            analyzeBlock(node, true);
            break;
        case NodeType::AssignStmt:
            analyzeAssign(node);
            break;
        case NodeType::IfStmt:
            analyzeIfStmt(node);
            break;
        case NodeType::WhileStmt:
            analyzeWhileStmt(node);
            break;
        case NodeType::ForStmt:
            analyzeForStmt(node);
            break;
        case NodeType::ReturnStmt:
            analyzeReturnStmt(node);
            break;
        case NodeType::PrintStmt:
            analyzePrintStmt(node);
            break;
        case NodeType::BreakStmt:
            analyzeBreakOrContinue(node, "break");
            break;
        case NodeType::ContinueStmt:
            analyzeBreakOrContinue(node, "continue");
            break;
        case NodeType::ExprStmt:
            if (!node->children.empty()) {
                node->dataType = analyzeExpr(node->children[0]);
            }
            break;
        case NodeType::Empty:
            node->dataType = DataType::UNKNOWN;
            break;
        default:
            analyzeExpr(node);
            break;
    }
}

void SemanticAnalyzer::analyzeIfStmt(ASTNode* stmt) {
    stmt->dataType = DataType::VOID;
    if (stmt->children.size() < 2) {
        return;
    }

    ASTNode* cond = stmt->children[0];
    const DataType condType = analyzeExpr(cond);
    if (condType != DataType::UNKNOWN && condType != DataType::BOOL) {
        reportError(
            SemanticErrorType::INVALID_CONDITION_TYPE,
            std::string("'if' condition must be of type 'bool', got '") +
                dataTypeToString(condType) + "'",
            cond);
    }

    analyzeStatementOrDecl(stmt->children[1]);
    if (stmt->children.size() >= 3) {
        analyzeStatementOrDecl(stmt->children[2]);
    }
}

void SemanticAnalyzer::analyzeWhileStmt(ASTNode* stmt) {
    stmt->dataType = DataType::VOID;
    if (stmt->children.size() < 2) {
        return;
    }

    ASTNode* cond = stmt->children[0];
    const DataType condType = analyzeExpr(cond);
    if (condType != DataType::UNKNOWN && condType != DataType::BOOL) {
        reportError(
            SemanticErrorType::INVALID_CONDITION_TYPE,
            std::string("'while' condition must be of type 'bool', got '") +
                dataTypeToString(condType) + "'",
            cond);
    }

    ++loopDepth_;
    analyzeStatementOrDecl(stmt->children[1]);
    --loopDepth_;
}

void SemanticAnalyzer::analyzeForStmt(ASTNode* stmt) {
    stmt->dataType = DataType::VOID;
    if (stmt->children.size() < 4) {
        return;
    }

    symbolTable_.enterScope();

    ASTNode* init = stmt->children[0];
    if (init->type != NodeType::Empty) {
        analyzeStatementOrDecl(init);
    }

    ASTNode* cond = stmt->children[1];
    if (cond->type != NodeType::Empty) {
        const DataType condType = analyzeExpr(cond);
        if (condType != DataType::UNKNOWN && condType != DataType::BOOL) {
            reportError(
                SemanticErrorType::INVALID_CONDITION_TYPE,
                std::string("'for' loop condition must be of type 'bool', got '") +
                    dataTypeToString(condType) + "'",
                cond);
        }
    }

    ASTNode* post = stmt->children[2];
    if (post->type != NodeType::Empty) {
        analyzeExpr(post);
    }

    ++loopDepth_;
    analyzeStatementOrDecl(stmt->children[3]);
    --loopDepth_;

    symbolTable_.exitScope();
}

void SemanticAnalyzer::analyzeReturnStmt(ASTNode* stmt) {
    if (!inFunction_) {
        reportError(
            SemanticErrorType::INVALID_RETURN,
            "'return' statement outside of function",
            stmt);
        stmt->dataType = DataType::UNKNOWN;
        return;
    }

    currentFunctionHasReturn_ = true;

    if (stmt->children.empty()) {
        if (currentReturnType_ != DataType::VOID) {
            reportError(
                SemanticErrorType::INVALID_RETURN,
                "Non-void function '" + currentFunctionName_ + "' must return a value",
                stmt);
        }
        stmt->dataType = DataType::VOID;
        return;
    }

    ASTNode* valueNode = stmt->children[0];
    const DataType valueType = analyzeExpr(valueNode);

    if (currentReturnType_ == DataType::VOID) {
        reportError(
            SemanticErrorType::INVALID_RETURN,
            "'void' function '" + currentFunctionName_ + "' cannot return a value",
            valueNode);
        stmt->dataType = DataType::VOID;
        return;
    }

    if (valueType != DataType::UNKNOWN && !isAssignable(currentReturnType_, valueType)) {
        reportError(
            SemanticErrorType::TYPE_MISMATCH,
            std::string("Return expression type '") + dataTypeToString(valueType) +
                "' does not match function return type '" +
                dataTypeToString(currentReturnType_) + "'",
            valueNode);
    }

    stmt->dataType = (valueType != DataType::UNKNOWN) ? valueType : currentReturnType_;
}

void SemanticAnalyzer::analyzePrintStmt(ASTNode* stmt) {
    stmt->dataType = DataType::VOID;
    if (stmt->children.empty()) {
        return;
    }
    ASTNode* expr = stmt->children[0];
    const DataType exprType = analyzeExpr(expr);
    if (exprType == DataType::VOID) {
        reportError(
            SemanticErrorType::TYPE_MISMATCH,
            "Cannot print expression of type 'void'",
            expr);
    }
}

void SemanticAnalyzer::analyzeBreakOrContinue(ASTNode* stmt, const char* keyword) {
    stmt->dataType = DataType::VOID;
    if (loopDepth_ <= 0) {
        reportError(
            SemanticErrorType::INVALID_CONTROL_FLOW,
            std::string("'") + keyword + "' statement must appear inside a loop",
            stmt);
    }
}

DataType SemanticAnalyzer::analyzeExpr(ASTNode* expr) {
    if (expr == nullptr) {
        return DataType::UNKNOWN;
    }

    switch (expr->type) {
        case NodeType::AssignStmt:
            return analyzeAssign(expr);
        case NodeType::BinaryExpr:
            return analyzeBinaryExpr(expr);
        case NodeType::UnaryExpr:
            return analyzeUnaryExpr(expr);
        case NodeType::PostfixExpr:
            return analyzePostfixExpr(expr);
        case NodeType::Literal:
            return analyzeLiteral(expr);
        case NodeType::Identifier:
            return analyzeIdentifierExpr(expr);
        case NodeType::CallExpr:
            return analyzeCallExpr(expr);
        case NodeType::ArrayAccess:
            return analyzeArrayAccessExpr(expr);
        default:
            expr->dataType = DataType::UNKNOWN;
            return DataType::UNKNOWN;
    }
}

DataType SemanticAnalyzer::analyzeLValueTarget(ASTNode* target, bool requireModifiable) {
    if (target == nullptr) {
        return DataType::UNKNOWN;
    }

    if (target->type != NodeType::Identifier && target->type != NodeType::ArrayAccess) {
        analyzeExpr(target);
        reportError(
            SemanticErrorType::INVALID_LVALUE,
            "Target expression is not a modifiable l-value",
            target);
        return DataType::UNKNOWN;
    }

    if (target->type == NodeType::ArrayAccess) {
        const DataType elemType = analyzeArrayAccessExpr(target);
        if (requireModifiable) {
            const Symbol* sym = symbolTable_.lookup(target->lexeme);
            if (sym != nullptr && sym->isConst) {
                reportError(
                    SemanticErrorType::CONST_REASSIGNMENT,
                    "Cannot modify 'final' constant '" + target->lexeme + "'",
                    target);
            }
        }
        return elemType;
    }

    // Identifier l-value
    const Symbol* sym = symbolTable_.lookup(target->lexeme);
    if (sym == nullptr) {
        reportError(
            SemanticErrorType::UNDECLARED_IDENTIFIER,
            "Undeclared identifier '" + target->lexeme + "'",
            target);
        target->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    if (sym->kind == SymbolKind::FUNCTION) {
        reportError(
            SemanticErrorType::INVALID_LVALUE,
            "Cannot assign to or modify function '" + target->lexeme + "'",
            target);
        target->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    if (sym->isArray) {
        reportError(
            SemanticErrorType::INVALID_ARRAY_ACCESS,
            "Array '" + target->lexeme + "' cannot be modified without an index",
            target);
        target->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    if (requireModifiable && sym->isConst) {
        reportError(
            SemanticErrorType::CONST_REASSIGNMENT,
            "Cannot reassign or modify 'final' constant '" + target->lexeme + "'",
            target);
    }

    target->dataType = sym->dataType;
    return sym->dataType;
}

DataType SemanticAnalyzer::analyzeAssign(ASTNode* assignNode) {
    if (assignNode->children.size() < 2) {
        assignNode->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    ASTNode* lhs = assignNode->children[0];
    ASTNode* rhs = assignNode->children[1];

    const DataType lhsType = analyzeLValueTarget(lhs, true);
    const DataType rhsType = analyzeExpr(rhs);

    if (lhsType != DataType::UNKNOWN && rhsType != DataType::UNKNOWN && !isAssignable(lhsType, rhsType)) {
        reportError(
            SemanticErrorType::TYPE_MISMATCH,
            std::string("Cannot assign expression of type '") + dataTypeToString(rhsType) +
                "' to target of type '" + dataTypeToString(lhsType) + "'",
            assignNode);
    }

    assignNode->dataType = lhsType;
    return lhsType;
}

DataType SemanticAnalyzer::analyzeBinaryExpr(ASTNode* expr) {
    if (expr->children.size() < 2) {
        expr->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    const DataType leftType = analyzeExpr(expr->children[0]);
    const DataType rightType = analyzeExpr(expr->children[1]);

    if (leftType == DataType::UNKNOWN || rightType == DataType::UNKNOWN) {
        expr->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    if (leftType == DataType::VOID || rightType == DataType::VOID) {
        reportError(
            SemanticErrorType::TYPE_MISMATCH,
            "Cannot apply operator '" + expr->lexeme + "' to 'void' expression",
            expr);
        expr->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    const std::string& op = expr->lexeme;

    if (op == "+" || op == "-" || op == "*" || op == "/") {
        if (!isNumeric(leftType) || !isNumeric(rightType)) {
            reportError(
                SemanticErrorType::TYPE_MISMATCH,
                std::string("Arithmetic operator '") + op + "' requires numeric operands, got '" +
                    dataTypeToString(leftType) + "' and '" + dataTypeToString(rightType) + "'",
                expr);
            expr->dataType = DataType::UNKNOWN;
            return DataType::UNKNOWN;
        }
        const DataType result =
            (leftType == DataType::FLOAT || rightType == DataType::FLOAT)
                ? DataType::FLOAT
                : DataType::INT;
        expr->dataType = result;
        return result;
    }

    if (op == "%") {
        if (leftType != DataType::INT || rightType != DataType::INT) {
            reportError(
                SemanticErrorType::TYPE_MISMATCH,
                std::string("Modulo operator '%' requires 'int' operands, got '") +
                    dataTypeToString(leftType) + "' and '" + dataTypeToString(rightType) + "'",
                expr);
            expr->dataType = DataType::UNKNOWN;
            return DataType::UNKNOWN;
        }
        expr->dataType = DataType::INT;
        return DataType::INT;
    }

    if (op == "<" || op == ">" || op == "<=" || op == ">=") {
        if (!isNumeric(leftType) || !isNumeric(rightType)) {
            reportError(
                SemanticErrorType::TYPE_MISMATCH,
                std::string("Relational operator '") + op + "' requires numeric operands, got '" +
                    dataTypeToString(leftType) + "' and '" + dataTypeToString(rightType) + "'",
                expr);
            expr->dataType = DataType::UNKNOWN;
            return DataType::UNKNOWN;
        }
        expr->dataType = DataType::BOOL;
        return DataType::BOOL;
    }

    if (op == "==" || op == "!=") {
        const bool compatible =
            (isNumeric(leftType) && isNumeric(rightType)) ||
            (leftType == DataType::BOOL && rightType == DataType::BOOL);
        if (!compatible) {
            reportError(
                SemanticErrorType::TYPE_MISMATCH,
                std::string("Equality operator '") + op + "' cannot compare '" +
                    dataTypeToString(leftType) + "' and '" + dataTypeToString(rightType) + "'",
                expr);
            expr->dataType = DataType::UNKNOWN;
            return DataType::UNKNOWN;
        }
        expr->dataType = DataType::BOOL;
        return DataType::BOOL;
    }

    if (op == "and" || op == "&&" || op == "or" || op == "||") {
        if (leftType != DataType::BOOL || rightType != DataType::BOOL) {
            reportError(
                SemanticErrorType::TYPE_MISMATCH,
                std::string("Logical operator '") + op + "' requires 'bool' operands, got '" +
                    dataTypeToString(leftType) + "' and '" + dataTypeToString(rightType) + "'",
                expr);
            expr->dataType = DataType::UNKNOWN;
            return DataType::UNKNOWN;
        }
        expr->dataType = DataType::BOOL;
        return DataType::BOOL;
    }

    expr->dataType = DataType::UNKNOWN;
    return DataType::UNKNOWN;
}

DataType SemanticAnalyzer::analyzeUnaryExpr(ASTNode* expr) {
    if (expr->children.empty()) {
        expr->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    ASTNode* operand = expr->children[0];
    const std::string& op = expr->lexeme;

    if (op == "++" || op == "--") {
        const DataType targetType = analyzeLValueTarget(operand, true);
        if (targetType != DataType::UNKNOWN && !isNumeric(targetType)) {
            reportError(
                SemanticErrorType::TYPE_MISMATCH,
                std::string("Operator '") + op + "' requires numeric operand, got '" +
                    dataTypeToString(targetType) + "'",
                expr);
            expr->dataType = DataType::UNKNOWN;
            return DataType::UNKNOWN;
        }
        expr->dataType = targetType;
        return targetType;
    }

    const DataType opType = analyzeExpr(operand);
    if (opType == DataType::UNKNOWN) {
        expr->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    if (op == "not" || op == "!") {
        if (opType != DataType::BOOL) {
            reportError(
                SemanticErrorType::TYPE_MISMATCH,
                std::string("Logical '") + op + "' requires 'bool' operand, got '" +
                    dataTypeToString(opType) + "'",
                expr);
            expr->dataType = DataType::UNKNOWN;
            return DataType::UNKNOWN;
        }
        expr->dataType = DataType::BOOL;
        return DataType::BOOL;
    }

    if (op == "+" || op == "-") {
        if (!isNumeric(opType)) {
            reportError(
                SemanticErrorType::TYPE_MISMATCH,
                std::string("Unary '") + op + "' requires numeric operand, got '" +
                    dataTypeToString(opType) + "'",
                expr);
            expr->dataType = DataType::UNKNOWN;
            return DataType::UNKNOWN;
        }
        expr->dataType = opType;
        return opType;
    }

    expr->dataType = DataType::UNKNOWN;
    return DataType::UNKNOWN;
}

DataType SemanticAnalyzer::analyzePostfixExpr(ASTNode* expr) {
    if (expr->children.empty()) {
        expr->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    ASTNode* operand = expr->children[0];
    const DataType targetType = analyzeLValueTarget(operand, true);
    if (targetType != DataType::UNKNOWN && !isNumeric(targetType)) {
        reportError(
            SemanticErrorType::TYPE_MISMATCH,
            std::string("Postfix operator '") + expr->lexeme +
                "' requires numeric operand, got '" + dataTypeToString(targetType) + "'",
            expr);
        expr->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    expr->dataType = targetType;
    return targetType;
}

DataType SemanticAnalyzer::analyzeLiteral(ASTNode* literal) {
    if (literal->lexeme == "true" || literal->lexeme == "false") {
        literal->dataType = DataType::BOOL;
        return DataType::BOOL;
    }
    if (literal->lexeme.find('.') != std::string::npos) {
        literal->dataType = DataType::FLOAT;
        return DataType::FLOAT;
    }
    literal->dataType = DataType::INT;
    return DataType::INT;
}

DataType SemanticAnalyzer::analyzeIdentifierExpr(ASTNode* idNode) {
    const Symbol* sym = symbolTable_.lookup(idNode->lexeme);
    if (sym == nullptr) {
        reportError(
            SemanticErrorType::UNDECLARED_IDENTIFIER,
            "Undeclared identifier '" + idNode->lexeme + "'",
            idNode);
        idNode->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    if (sym->kind == SymbolKind::FUNCTION) {
        reportError(
            SemanticErrorType::TYPE_MISMATCH,
            "Function '" + idNode->lexeme + "' cannot be used as a value without calling it",
            idNode);
        idNode->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    if (sym->isArray) {
        reportError(
            SemanticErrorType::INVALID_ARRAY_ACCESS,
            "Array '" + idNode->lexeme + "' cannot be used without an index",
            idNode);
        idNode->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    idNode->dataType = sym->dataType;
    return sym->dataType;
}

DataType SemanticAnalyzer::analyzeCallExpr(ASTNode* callNode) {
    // Always evaluate arguments first to catch nested errors and annotate argument types.
    std::vector<DataType> argTypes;
    argTypes.reserve(callNode->children.size());
    for (ASTNode* arg : callNode->children) {
        argTypes.push_back(analyzeExpr(arg));
    }

    const Symbol* sym = symbolTable_.lookup(callNode->lexeme);
    if (sym == nullptr) {
        reportError(
            SemanticErrorType::UNDECLARED_FUNCTION,
            "Call to undeclared function '" + callNode->lexeme + "'",
            callNode);
        callNode->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    if (sym->kind != SymbolKind::FUNCTION) {
        reportError(
            SemanticErrorType::NOT_CALLABLE,
            "'" + callNode->lexeme + "' is not a function and cannot be called",
            callNode);
        callNode->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    if (argTypes.size() != sym->paramTypes.size()) {
        reportError(
            SemanticErrorType::ARGUMENT_COUNT_MISMATCH,
            "Function '" + callNode->lexeme + "' expects " +
                std::to_string(sym->paramTypes.size()) + " argument(s), got " +
                std::to_string(argTypes.size()),
            callNode);
    }

    const std::size_t count = std::min(argTypes.size(), sym->paramTypes.size());
    for (std::size_t i = 0; i < count; ++i) {
        if (!isAssignable(sym->paramTypes[i], argTypes[i])) {
            reportError(
                SemanticErrorType::TYPE_MISMATCH,
                std::string("Argument ") + std::to_string(i + 1) + " of function '" +
                    callNode->lexeme + "' expects '" + dataTypeToString(sym->paramTypes[i]) +
                    "', got '" + dataTypeToString(argTypes[i]) + "'",
                callNode->children[i]);
        }
    }

    callNode->dataType = sym->dataType;
    return sym->dataType;
}

DataType SemanticAnalyzer::analyzeArrayAccessExpr(ASTNode* accessNode) {
    DataType idxType = DataType::UNKNOWN;
    if (!accessNode->children.empty()) {
        idxType = analyzeExpr(accessNode->children[0]);
        if (idxType != DataType::UNKNOWN && idxType != DataType::INT) {
            reportError(
                SemanticErrorType::INVALID_ARRAY_ACCESS,
                std::string("Array index must be of type 'int', got '") +
                    dataTypeToString(idxType) + "'",
                accessNode->children[0]);
        }
    }

    const Symbol* sym = symbolTable_.lookup(accessNode->lexeme);
    if (sym == nullptr) {
        reportError(
            SemanticErrorType::UNDECLARED_IDENTIFIER,
            "Undeclared array '" + accessNode->lexeme + "'",
            accessNode);
        accessNode->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    if (!sym->isArray) {
        reportError(
            SemanticErrorType::INVALID_ARRAY_ACCESS,
            "'" + accessNode->lexeme + "' is not an array",
            accessNode);
        accessNode->dataType = DataType::UNKNOWN;
        return DataType::UNKNOWN;
    }

    accessNode->dataType = sym->dataType;
    return sym->dataType;
}

} // namespace minic

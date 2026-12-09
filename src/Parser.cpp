#include "../include/Parser.h"

#include <utility>

namespace minic {

Parser::Parser(std::vector<Token> tokens)
    : tokens_(std::move(tokens)),
      current_(0) {
    if (tokens_.empty() || tokens_.back().type != TokenType::END_OF_FILE) {
        int eofLine = 1;
        int eofCol = 1;
        if (!tokens_.empty()) {
            const Token& last = tokens_.back();
            eofLine = last.line;
            eofCol = last.column + static_cast<int>(last.lexeme.size());
        }
        tokens_.push_back(Token{TokenType::END_OF_FILE, "", eofLine, eofCol});
    }
}

const Token& Parser::peek() const {
    return tokens_[current_];
}

const Token& Parser::previous() const {
    return tokens_[current_ > 0 ? current_ - 1 : 0];
}

bool Parser::isAtEnd() const {
    return peek().type == TokenType::END_OF_FILE;
}

bool Parser::check(TokenType type) const {
    return peek().type == type;
}

const Token& Parser::advance() {
    if (!isAtEnd()) {
        ++current_;
    }
    return previous();
}

bool Parser::match(TokenType type) {
    if (!check(type)) {
        return false;
    }
    advance();
    return true;
}

bool Parser::expect(TokenType type, const std::string& message) {
    if (check(type)) {
        advance();
        return true;
    }
    reportError(peek(), message);
    return false;
}

bool Parser::isValueType(TokenType type) {
    return type == TokenType::INT ||
           type == TokenType::BOOL ||
           type == TokenType::FLOAT;
}

bool Parser::isTopDeclStart(TokenType type) {
    return isValueType(type) ||
           type == TokenType::FINAL ||
           type == TokenType::VOID;
}

bool Parser::isExprStart(TokenType type) {
    switch (type) {
        case TokenType::DECREMENT:
        case TokenType::FALSE:
        case TokenType::FLOAT_LITERAL:
        case TokenType::IDENTIFIER:
        case TokenType::INCREMENT:
        case TokenType::INTEGER_LITERAL:
        case TokenType::LPAREN:
        case TokenType::MINUS:
        case TokenType::NOT:
        case TokenType::PLUS:
        case TokenType::TRUE:
            return true;
        default:
            return false;
    }
}

bool Parser::isSimpleStmtStart(TokenType type) {
    return type == TokenType::BREAK ||
           type == TokenType::CONTINUE ||
           type == TokenType::PRINT ||
           type == TokenType::RETURN ||
           isExprStart(type);
}

bool Parser::isStatementStart(TokenType type) {
    return type == TokenType::IF ||
           type == TokenType::WHILE ||
           type == TokenType::FOR ||
           type == TokenType::LBRACE ||
           isSimpleStmtStart(type);
}

bool Parser::isBlockItemStart(TokenType type) {
    return isValueType(type) ||
           type == TokenType::FINAL ||
           isStatementStart(type);
}

bool Parser::isForInitStart(TokenType type) {
    return isValueType(type) || isExprStart(type);
}

void Parser::reportError(const Token& token, const std::string& message) {
    std::string found = (token.type == TokenType::END_OF_FILE)
                            ? "<EOF>"
                            : token.lexeme;
    errors_.push_back(SyntaxError{
        "Syntax Error",
        message,
        found,
        token.line,
        token.column
    });
}

void Parser::synchronizeTopLevel() {
    if (isTopDeclStart(peek().type)) {
        return;
    }

    if (!isAtEnd()) {
        if (check(TokenType::SEMICOLON)) {
            advance();
            return;
        }
        advance();
    }

    while (!isAtEnd()) {
        if (previous().type == TokenType::SEMICOLON ||
            previous().type == TokenType::RBRACE) {
            return;
        }
        if (isTopDeclStart(peek().type)) {
            return;
        }
        advance();
    }
}

void Parser::synchronizeBlock() {
    if (!isAtEnd() && !check(TokenType::RBRACE)) {
        if (check(TokenType::SEMICOLON)) {
            advance();
            return;
        }
        advance();
    }

    while (!isAtEnd() && !check(TokenType::RBRACE)) {
        if (previous().type == TokenType::SEMICOLON ||
            previous().type == TokenType::RBRACE) {
            return;
        }
        if (isValueType(peek().type) ||
            peek().type == TokenType::FINAL ||
            peek().type == TokenType::IF ||
            peek().type == TokenType::WHILE ||
            peek().type == TokenType::FOR ||
            peek().type == TokenType::RETURN ||
            peek().type == TokenType::PRINT ||
            peek().type == TokenType::BREAK ||
            peek().type == TokenType::CONTINUE ||
            peek().type == TokenType::LBRACE) {
            return;
        }
        advance();
    }
}

void Parser::synchronizeAfterStatementError() {
    while (!isAtEnd()) {
        if (check(TokenType::SEMICOLON)) {
            advance();
            return;
        }
        if (check(TokenType::RBRACE) ||
            isValueType(peek().type) ||
            peek().type == TokenType::FINAL ||
            peek().type == TokenType::VOID ||
            peek().type == TokenType::IF ||
            peek().type == TokenType::WHILE ||
            peek().type == TokenType::FOR ||
            peek().type == TokenType::RETURN ||
            peek().type == TokenType::PRINT ||
            peek().type == TokenType::BREAK ||
            peek().type == TokenType::CONTINUE ||
            peek().type == TokenType::LBRACE) {
            return;
        }
        advance();
    }
}

ASTNode* Parser::parse() {
    current_ = 0;
    errors_.clear();

    ASTNode* root = parseProgram();
    if (hasErrors()) {
        deleteAST(root);
        return nullptr;
    }
    return root;
}

const std::vector<SyntaxError>& Parser::getErrors() const {
    return errors_;
}

bool Parser::hasErrors() const {
    return !errors_.empty();
}

ASTNode* Parser::parseProgram() {
    const Token& first = peek();
    ASTNode* program = createASTNode(NodeType::Program, "program", first.line, first.column);
    parseTopDeclList(program);
    return program;
}

void Parser::parseTopDeclList(ASTNode* program) {
    if (isAtEnd()) {
        return;
    }

    const std::size_t before = current_;
    if (isTopDeclStart(peek().type)) {
        addASTChild(program, parseTopDecl());
    } else {
        reportError(peek(), "Expected top-level declaration");
        synchronizeTopLevel();
    }

    if (current_ == before && !isAtEnd()) {
        advance();
    }
    parseTopDeclList(program);
}

ASTNode* Parser::parseTopDecl() {
    if (check(TokenType::FINAL)) {
        return parseConstDecl();
    }

    if (check(TokenType::VOID)) {
        const Token& voidTok = advance();
        ASTNode* returnType = createASTNode(NodeType::Type, voidTok.lexeme, voidTok.line, voidTok.column);

        if (!check(TokenType::IDENTIFIER)) {
            reportError(peek(), "Expected function identifier after 'void'");
            deleteAST(returnType);
            synchronizeTopLevel();
            return nullptr;
        }
        const Token& nameTok = advance();

        if (!check(TokenType::LPAREN)) {
            reportError(peek(), "Expected '(' after 'void' function name '" + nameTok.lexeme + "'");
            deleteAST(returnType);
            synchronizeTopLevel();
            return nullptr;
        }

        return parseFunctionDecl(returnType, nameTok);
    }

    ASTNode* typeNode = parseValueType();
    if (!check(TokenType::IDENTIFIER)) {
        reportError(peek(), "Expected identifier after type '" + typeNode->lexeme + "'");
        deleteAST(typeNode);
        synchronizeTopLevel();
        return nullptr;
    }

    const Token& idTok = advance();
    return parseTopDeclTail(typeNode, idTok);
}

ASTNode* Parser::parseTopDeclTail(ASTNode* typeNode, const Token& idTok) {
    if (check(TokenType::LPAREN)) {
        return parseFunctionDecl(typeNode, idTok);
    }

    if (!check(TokenType::LBRACKET) && !check(TokenType::ASSIGN) &&
        !check(TokenType::SEMICOLON)) {
        reportError(peek(), "Expected '(', '[', '=', or ';' after identifier '" + idTok.lexeme + "'");
        deleteAST(typeNode);
        synchronizeTopLevel();
        return nullptr;
    }

    ASTNode* decl = createASTNode(NodeType::VarDecl, idTok.lexeme, typeNode->line, typeNode->column);
    addASTChild(decl, typeNode);
    parseVarTail(decl, typeNode);

    if (!expect(TokenType::SEMICOLON, "Expected ';' after variable declaration")) {
        synchronizeAfterStatementError();
    }
    return decl;
}

ASTNode* Parser::parseValueType() {
    const Token& tok = advance();
    return createASTNode(NodeType::Type, tok.lexeme, tok.line, tok.column);
}

ASTNode* Parser::parseVarDecl() {
    ASTNode* typeNode = parseValueType();
    if (!check(TokenType::IDENTIFIER)) {
        reportError(peek(), "Expected variable identifier after type '" + typeNode->lexeme + "'");
        deleteAST(typeNode);
        synchronizeAfterStatementError();
        return nullptr;
    }

    const Token& idTok = advance();
    ASTNode* decl = createASTNode(NodeType::VarDecl, idTok.lexeme, typeNode->line, typeNode->column);
    addASTChild(decl, typeNode);
    parseVarTail(decl, typeNode);

    if (!expect(TokenType::SEMICOLON, "Expected ';' after variable declaration")) {
        synchronizeAfterStatementError();
    }
    return decl;
}

ASTNode* Parser::parseVarDeclNoSemi() {
    ASTNode* typeNode = parseValueType();
    if (!check(TokenType::IDENTIFIER)) {
        reportError(peek(), "Expected variable identifier after type '" + typeNode->lexeme + "'");
        deleteAST(typeNode);
        return nullptr;
    }

    const Token& idTok = advance();
    ASTNode* decl = createASTNode(NodeType::VarDecl, idTok.lexeme, typeNode->line, typeNode->column);
    addASTChild(decl, typeNode);
    parseVarTail(decl, typeNode);
    return decl;
}

void Parser::parseVarTail(ASTNode* decl, ASTNode* typeNode) {
    if (match(TokenType::LBRACKET)) {
        if (check(TokenType::INTEGER_LITERAL)) {
            const Token& sizeTok = advance();
            ASTNode* sizeNode = createASTNode(NodeType::Literal, sizeTok.lexeme, sizeTok.line, sizeTok.column);
            // Preserve the existing AST layout: array size is a child of the type node.
            addASTChild(typeNode, sizeNode);
        } else {
            reportError(peek(), "Expected integer literal for array size");
        }
        expect(TokenType::RBRACKET, "Expected ']' after array size");
        parseOptArrayInit(decl);
        return;
    }

    parseOptScalarInit(decl);
}

void Parser::parseOptArrayInit(ASTNode* decl) {
    if (!match(TokenType::ASSIGN)) {
        return;
    }

    if (expect(TokenType::LBRACE, "Expected '{' for array initializer list")) {
        ASTNode* initList = parseInitList();
        addASTChild(decl, initList);
        expect(TokenType::RBRACE, "Expected '}' after array initializer list");
    }
}

void Parser::parseOptScalarInit(ASTNode* decl) {
    if (match(TokenType::ASSIGN)) {
        addASTChild(decl, parseExpr());
    }
}

ASTNode* Parser::parseConstDecl() {
    const Token& finalTok = advance(); // FINAL
    ASTNode* decl = createASTNode(NodeType::ConstDecl, "", finalTok.line, finalTok.column);

    if (!isValueType(peek().type)) {
        reportError(peek(), "Expected value type ('int', 'bool', or 'float') after 'final'");
        synchronizeAfterStatementError();
        return decl;
    }
    ASTNode* typeNode = parseValueType();
    addASTChild(decl, typeNode);

    if (!check(TokenType::IDENTIFIER)) {
        reportError(peek(), "Expected constant identifier after type");
        synchronizeAfterStatementError();
        return decl;
    }
    const Token& idTok = advance();
    decl->lexeme = idTok.lexeme;

    if (!expect(TokenType::ASSIGN, "Expected '=' in constant declaration")) {
        synchronizeAfterStatementError();
        return decl;
    }

    ASTNode* initExpr = parseExpr();
    addASTChild(decl, initExpr);

    if (!expect(TokenType::SEMICOLON, "Expected ';' after constant declaration")) {
        synchronizeAfterStatementError();
    }

    return decl;
}

ASTNode* Parser::parseFunctionDecl(ASTNode* returnTypeNode, const Token& nameTok) {
    ASTNode* func = createASTNode(NodeType::FunctionDecl,
                                  nameTok.lexeme,
                                  returnTypeNode->line,
                                  returnTypeNode->column);
    addASTChild(func, returnTypeNode);

    const Token& lparenTok = advance(); // LPAREN
    addASTChild(func, parseOptParamList(lparenTok));

    if (!expect(TokenType::RPAREN, "Expected ')' after function parameter list")) {
        // Preserve the existing recovery behavior for a missing right parenthesis.
        if (!check(TokenType::LBRACE)) {
            synchronizeFunctionHeader();
            match(TokenType::RPAREN);
        }
    }

    if (check(TokenType::LBRACE)) {
        addASTChild(func, parseBlock());
    } else {
        reportError(peek(), "Expected '{' for function body");
        synchronizeTopLevel();
    }

    return func;
}

void Parser::synchronizeFunctionHeader() {
    if (isAtEnd() || check(TokenType::RPAREN) || check(TokenType::LBRACE) ||
        isTopDeclStart(peek().type)) {
        return;
    }
    advance();
    synchronizeFunctionHeader();
}

ASTNode* Parser::parseOptParamList(const Token& lparenTok) {
    if (isValueType(peek().type)) {
        return parseParamList();
    }
    return createASTNode(NodeType::ParamList, "", lparenTok.line, lparenTok.column);
}

ASTNode* Parser::parseParamList() {
    const Token& start = peek();
    ASTNode* list = createASTNode(NodeType::ParamList, "", start.line, start.column);
    addASTChild(list, parseParam());
    parseParamListTail(list);
    return list;
}

void Parser::parseParamListTail(ASTNode* list) {
    if (!match(TokenType::COMMA)) {
        return;
    }
    addASTChild(list, parseParam());
    parseParamListTail(list);
}

ASTNode* Parser::parseParam() {
    if (!isValueType(peek().type)) {
        reportError(peek(), "Expected parameter type ('int', 'bool', or 'float')");
        return nullptr;
    }
    ASTNode* typeNode = parseValueType();

    if (!check(TokenType::IDENTIFIER)) {
        reportError(peek(), "Expected parameter identifier after type '" + typeNode->lexeme + "'");
        deleteAST(typeNode);
        return nullptr;
    }
    const Token& idTok = advance();
    ASTNode* param = createASTNode(NodeType::Param, idTok.lexeme, typeNode->line, typeNode->column);
    addASTChild(param, typeNode);
    return param;
}

ASTNode* Parser::parseInitList() {
    const Token& start = peek();
    ASTNode* list = createASTNode(NodeType::InitList, "", start.line, start.column);
    addASTChild(list, parseExpr());
    parseInitListTail(list);
    return list;
}

void Parser::parseInitListTail(ASTNode* list) {
    if (!match(TokenType::COMMA)) {
        return;
    }
    addASTChild(list, parseExpr());
    parseInitListTail(list);
}

ASTNode* Parser::parseBlock() {
    const Token& lbrace = advance(); // LBRACE
    ASTNode* block = createASTNode(NodeType::Block, "{}", lbrace.line, lbrace.column);

    parseBlockItemList(block);
    expect(TokenType::RBRACE, "Expected '}' at end of block");
    return block;
}

void Parser::parseBlockItemList(ASTNode* block) {
    if (isAtEnd() || check(TokenType::RBRACE)) {
        return;
    }

    const std::size_t before = current_;
    if (isBlockItemStart(peek().type)) {
        addASTChild(block, parseBlockItem());
    } else {
        reportError(peek(), "Unexpected token '" + peek().lexeme + "' in block");
        synchronizeBlock();
    }

    if (current_ == before && !isAtEnd() && !check(TokenType::RBRACE)) {
        advance();
    }
    parseBlockItemList(block);
}

ASTNode* Parser::parseBlockItem() {
    if (isValueType(peek().type)) {
        return parseVarDecl();
    }
    if (check(TokenType::FINAL)) {
        return parseConstDecl();
    }
    return parseStatement();
}

ASTNode* Parser::parseStatement() {
    if (check(TokenType::IF)) {
        return parseIfStmt();
    }
    if (check(TokenType::WHILE)) {
        return parseWhileStmt();
    }
    if (check(TokenType::FOR)) {
        return parseForStmt();
    }
    if (check(TokenType::LBRACE)) {
        return parseBlock();
    }
    if (isSimpleStmtStart(peek().type)) {
        return parseSimpleStmt();
    }

    reportError(peek(), "Expected statement");
    return createASTNode(NodeType::Empty, "<error>", peek().line, peek().column);
}

ASTNode* Parser::parseSimpleStmt() {
    if (check(TokenType::BREAK)) {
        return parseBreakStmt();
    }
    if (check(TokenType::CONTINUE)) {
        return parseContinueStmt();
    }
    if (check(TokenType::RETURN)) {
        return parseReturnStmt();
    }
    if (check(TokenType::PRINT)) {
        return parsePrintStmt();
    }
    return parseExprStmt();
}

ASTNode* Parser::parseExprStmt() {
    const Token& start = peek();
    ASTNode* expr = parseExpr();

    if (!expect(TokenType::SEMICOLON, "Expected ';' after expression")) {
        synchronizeAfterStatementError();
    }

    if (expr != nullptr && expr->type == NodeType::AssignStmt) {
        return expr;
    }

    ASTNode* stmt = createASTNode(NodeType::ExprStmt, "", start.line, start.column);
    addASTChild(stmt, expr);
    return stmt;
}

ASTNode* Parser::parsePrintStmt() {
    const Token& tok = advance(); // PRINT
    ASTNode* stmt = createASTNode(NodeType::PrintStmt, tok.lexeme, tok.line, tok.column);
    addASTChild(stmt, parseExpr());

    if (!expect(TokenType::SEMICOLON, "Expected ';' after print statement")) {
        synchronizeAfterStatementError();
    }
    return stmt;
}

ASTNode* Parser::parseReturnStmt() {
    const Token& tok = advance(); // RETURN
    ASTNode* stmt = createASTNode(NodeType::ReturnStmt, tok.lexeme, tok.line, tok.column);

    ASTNode* expr = parseOptExpr();
    if (expr != nullptr) {
        addASTChild(stmt, expr);
    }

    if (!expect(TokenType::SEMICOLON, "Expected ';' after return statement")) {
        synchronizeAfterStatementError();
    }
    return stmt;
}

ASTNode* Parser::parseOptExpr() {
    if (!isExprStart(peek().type)) {
        return nullptr;
    }
    return parseExpr();
}

ASTNode* Parser::parseBreakStmt() {
    const Token& tok = advance(); // BREAK
    ASTNode* stmt = createASTNode(NodeType::BreakStmt, tok.lexeme, tok.line, tok.column);

    if (!expect(TokenType::SEMICOLON, "Expected ';' after 'break'")) {
        synchronizeAfterStatementError();
    }
    return stmt;
}

ASTNode* Parser::parseContinueStmt() {
    const Token& tok = advance(); // CONTINUE
    ASTNode* stmt = createASTNode(NodeType::ContinueStmt, tok.lexeme, tok.line, tok.column);

    if (!expect(TokenType::SEMICOLON, "Expected ';' after 'continue'")) {
        synchronizeAfterStatementError();
    }
    return stmt;
}

ASTNode* Parser::parseIfStmt() {
    const Token& ifTok = advance(); // IF
    ASTNode* stmt = createASTNode(NodeType::IfStmt, ifTok.lexeme, ifTok.line, ifTok.column);

    expect(TokenType::LPAREN, "Expected '(' after 'if'");
    addASTChild(stmt, parseExpr());
    expect(TokenType::RPAREN, "Expected ')' after 'if' condition");

    addASTChild(stmt, parseIfBody());
    parseOptElse(stmt);
    return stmt;
}

void Parser::parseOptElse(ASTNode* ifStmt) {
    if (match(TokenType::ELSE)) {
        addASTChild(ifStmt, parseIfBody());
    }
}

ASTNode* Parser::parseIfBody() {
    if (check(TokenType::LBRACE)) {
        return parseBlock();
    }
    if (isSimpleStmtStart(peek().type)) {
        return parseSimpleStmt();
    }
    reportError(peek(), "Expected block '{...}' or simple statement in 'if'/'else' branch");
    return createASTNode(NodeType::Empty, "<error>", peek().line, peek().column);
}

ASTNode* Parser::parseWhileStmt() {
    const Token& whileTok = advance(); // WHILE
    ASTNode* stmt = createASTNode(NodeType::WhileStmt, whileTok.lexeme, whileTok.line, whileTok.column);

    expect(TokenType::LPAREN, "Expected '(' after 'while'");
    addASTChild(stmt, parseExpr());
    expect(TokenType::RPAREN, "Expected ')' after 'while' condition");

    addASTChild(stmt, parseStatement());
    return stmt;
}

ASTNode* Parser::parseForStmt() {
    const Token& forTok = advance(); // FOR
    ASTNode* stmt = createASTNode(NodeType::ForStmt, forTok.lexeme, forTok.line, forTok.column);

    expect(TokenType::LPAREN, "Expected '(' after 'for'");

    const bool hasForInit = isForInitStart(peek().type);
    ASTNode* init = parseOptForInit();
    if (hasForInit) {
        addASTChild(stmt, init);
    } else {
        addASTChild(stmt, createASTNode(NodeType::Empty, "", peek().line, peek().column));
    }
    expect(TokenType::SEMICOLON, "Expected ';' after 'for' initializer");

    ASTNode* condition = parseOptExpr();
    if (condition != nullptr) {
        addASTChild(stmt, condition);
    } else {
        addASTChild(stmt, createASTNode(NodeType::Empty, "", peek().line, peek().column));
    }
    expect(TokenType::SEMICOLON, "Expected ';' after 'for' condition");

    ASTNode* update = parseOptExpr();
    if (update != nullptr) {
        addASTChild(stmt, update);
    } else {
        addASTChild(stmt, createASTNode(NodeType::Empty, "", peek().line, peek().column));
    }
    expect(TokenType::RPAREN, "Expected ')' after 'for' clauses");

    addASTChild(stmt, parseStatement());
    return stmt;
}

ASTNode* Parser::parseOptForInit() {
    if (!isForInitStart(peek().type)) {
        return nullptr;
    }
    return parseForInit();
}

ASTNode* Parser::parseForInit() {
    if (isValueType(peek().type)) {
        return parseVarDeclNoSemi();
    }
    return parseExpr();
}

ASTNode* Parser::parseExpr() {
    return parseAssignExpr();
}

ASTNode* Parser::parseAssignExpr() {
    ASTNode* lhs = parseOrExpr();
    return parseOptAssign(lhs);
}

ASTNode* Parser::parseOptAssign(ASTNode* lhs) {
    if (!match(TokenType::ASSIGN)) {
        return lhs;
    }

    const Token& assignTok = previous();
    ASTNode* rhs = parseAssignExpr();
    ASTNode* assignNode = createASTNode(NodeType::AssignStmt,
                                        assignTok.lexeme,
                                        assignTok.line,
                                        assignTok.column);
    addASTChild(assignNode, lhs);
    addASTChild(assignNode, rhs);
    return assignNode;
}

ASTNode* Parser::parseOrExpr() {
    return parseOrTail(parseAndExpr());
}

ASTNode* Parser::parseOrTail(ASTNode* left) {
    if (!check(TokenType::OR)) {
        return left;
    }

    const Token& op = advance();
    ASTNode* right = parseAndExpr();
    ASTNode* combined = createASTNode(NodeType::BinaryExpr, op.lexeme, op.line, op.column);
    addASTChild(combined, left);
    addASTChild(combined, right);
    return parseOrTail(combined);
}

ASTNode* Parser::parseAndExpr() {
    return parseAndTail(parseEqExpr());
}

ASTNode* Parser::parseAndTail(ASTNode* left) {
    if (!check(TokenType::AND)) {
        return left;
    }

    const Token& op = advance();
    ASTNode* right = parseEqExpr();
    ASTNode* combined = createASTNode(NodeType::BinaryExpr, op.lexeme, op.line, op.column);
    addASTChild(combined, left);
    addASTChild(combined, right);
    return parseAndTail(combined);
}

ASTNode* Parser::parseEqExpr() {
    return parseEqTail(parseRelExpr());
}

ASTNode* Parser::parseEqTail(ASTNode* left) {
    if (!check(TokenType::EQUAL) && !check(TokenType::NOT_EQUAL)) {
        return left;
    }

    const Token& op = advance();
    ASTNode* right = parseRelExpr();
    ASTNode* combined = createASTNode(NodeType::BinaryExpr, op.lexeme, op.line, op.column);
    addASTChild(combined, left);
    addASTChild(combined, right);
    return parseEqTail(combined);
}

ASTNode* Parser::parseRelExpr() {
    return parseRelTail(parseAddExpr());
}

ASTNode* Parser::parseRelTail(ASTNode* left) {
    if (!check(TokenType::LESS) && !check(TokenType::GREATER) &&
        !check(TokenType::LESS_EQUAL) && !check(TokenType::GREATER_EQUAL)) {
        return left;
    }

    const Token& op = advance();
    ASTNode* right = parseAddExpr();
    ASTNode* combined = createASTNode(NodeType::BinaryExpr, op.lexeme, op.line, op.column);
    addASTChild(combined, left);
    addASTChild(combined, right);
    return parseRelTail(combined);
}

ASTNode* Parser::parseAddExpr() {
    return parseAddTail(parseMulExpr());
}

ASTNode* Parser::parseAddTail(ASTNode* left) {
    if (!check(TokenType::PLUS) && !check(TokenType::MINUS)) {
        return left;
    }

    const Token& op = advance();
    ASTNode* right = parseMulExpr();
    ASTNode* combined = createASTNode(NodeType::BinaryExpr, op.lexeme, op.line, op.column);
    addASTChild(combined, left);
    addASTChild(combined, right);
    return parseAddTail(combined);
}

ASTNode* Parser::parseMulExpr() {
    return parseMulTail(parseUnaryExpr());
}

ASTNode* Parser::parseMulTail(ASTNode* left) {
    if (!check(TokenType::MULTIPLY) && !check(TokenType::DIVIDE) &&
        !check(TokenType::MODULO)) {
        return left;
    }

    const Token& op = advance();
    ASTNode* right = parseUnaryExpr();
    ASTNode* combined = createASTNode(NodeType::BinaryExpr, op.lexeme, op.line, op.column);
    addASTChild(combined, left);
    addASTChild(combined, right);
    return parseMulTail(combined);
}

ASTNode* Parser::parseUnaryExpr() {
    if (match(TokenType::NOT) || match(TokenType::PLUS) || match(TokenType::MINUS)) {
        const Token& op = previous();
        ASTNode* operand = parseUnaryExpr();
        ASTNode* node = createASTNode(NodeType::UnaryExpr, op.lexeme, op.line, op.column);
        addASTChild(node, operand);
        return node;
    }

    if (match(TokenType::INCREMENT) || match(TokenType::DECREMENT)) {
        const Token& op = previous();
        ASTNode* target = parseLValue();
        ASTNode* node = createASTNode(NodeType::UnaryExpr, op.lexeme, op.line, op.column);
        addASTChild(node, target);
        return node;
    }

    return parsePostfixExpr();
}

ASTNode* Parser::parsePostfixExpr() {
    return parsePostfixTail(parsePrimary());
}

ASTNode* Parser::parsePostfixTail(ASTNode* expr) {
    if (!check(TokenType::INCREMENT) && !check(TokenType::DECREMENT)) {
        return expr;
    }

    const Token& op = advance();
    ASTNode* post = createASTNode(NodeType::PostfixExpr, op.lexeme, op.line, op.column);
    addASTChild(post, expr);
    return parsePostfixTail(post);
}

ASTNode* Parser::parsePrimary() {
    if (match(TokenType::INTEGER_LITERAL) || match(TokenType::FLOAT_LITERAL) ||
        match(TokenType::TRUE) || match(TokenType::FALSE)) {
        const Token& lit = previous();
        return createASTNode(NodeType::Literal, lit.lexeme, lit.line, lit.column);
    }

    if (match(TokenType::IDENTIFIER)) {
        return parseIdentifierSuffix(previous());
    }

    if (match(TokenType::LPAREN)) {
        ASTNode* inner = parseExpr();
        expect(TokenType::RPAREN, "Expected ')' after parenthesized expression");
        return inner;
    }

    reportError(peek(), "Expected expression");
    return createASTNode(NodeType::Empty, "<error>", peek().line, peek().column);
}

ASTNode* Parser::parseIdentifierSuffix(const Token& idTok) {
    if (match(TokenType::LPAREN)) {
        ASTNode* call = createASTNode(NodeType::CallExpr, idTok.lexeme, idTok.line, idTok.column);
        parseOptArgList(call);
        expect(TokenType::RPAREN, "Expected ')' after function arguments");
        return call;
    }

    if (match(TokenType::LBRACKET)) {
        ASTNode* access = createASTNode(NodeType::ArrayAccess, idTok.lexeme, idTok.line, idTok.column);
        addASTChild(access, parseExpr());
        expect(TokenType::RBRACKET, "Expected ']' after array index");
        return access;
    }

    return createASTNode(NodeType::Identifier, idTok.lexeme, idTok.line, idTok.column);
}

ASTNode* Parser::parseLValue() {
    if (!check(TokenType::IDENTIFIER)) {
        reportError(peek(), "Expected identifier as increment/decrement operand");
        return createASTNode(NodeType::Empty, "<error>", peek().line, peek().column);
    }

    const Token& idTok = advance();
    return parseOptIndex(idTok);
}

ASTNode* Parser::parseOptIndex(const Token& idTok) {
    if (match(TokenType::LBRACKET)) {
        ASTNode* access = createASTNode(NodeType::ArrayAccess, idTok.lexeme, idTok.line, idTok.column);
        addASTChild(access, parseExpr());
        expect(TokenType::RBRACKET, "Expected ']' after array index");
        return access;
    }

    return createASTNode(NodeType::Identifier, idTok.lexeme, idTok.line, idTok.column);
}

void Parser::parseOptArgList(ASTNode* callNode) {
    if (isExprStart(peek().type)) {
        parseArgList(callNode);
    }
}

void Parser::parseArgList(ASTNode* callNode) {
    addASTChild(callNode, parseExpr());
    parseArgListTail(callNode);
}

void Parser::parseArgListTail(ASTNode* callNode) {
    if (!match(TokenType::COMMA)) {
        return;
    }
    addASTChild(callNode, parseExpr());
    parseArgListTail(callNode);
}

} // namespace minic

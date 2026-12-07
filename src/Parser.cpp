#include "Parser.h"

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

    while (!isAtEnd()) {
        const std::size_t before = current_;
        if (isTopDeclStart(peek().type)) {
            ASTNode* decl = parseTopDecl();
            addASTChild(program, decl);
        } else {
            reportError(peek(), "Expected top-level declaration");
            synchronizeTopLevel();
        }
        if (current_ == before) {
            advance();
        }
    }

    return program;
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

    // ValueType IDENTIFIER TopDeclTail
    ASTNode* typeNode = parseValueType();
    if (!check(TokenType::IDENTIFIER)) {
        reportError(peek(), "Expected identifier after type '" + typeNode->lexeme + "'");
        deleteAST(typeNode);
        synchronizeTopLevel();
        return nullptr;
    }
    const Token& idTok = advance();

    if (check(TokenType::LPAREN)) {
        return parseFunctionDecl(typeNode, idTok);
    }

    if (check(TokenType::LBRACKET) || check(TokenType::ASSIGN) || check(TokenType::SEMICOLON)) {
        return parseVarDeclWithHeader(typeNode, idTok, true);
    }

    reportError(peek(), "Expected '(', '[', '=', or ';' after identifier '" + idTok.lexeme + "'");
    deleteAST(typeNode);
    synchronizeTopLevel();
    return nullptr;
}

ASTNode* Parser::parseValueType() {
    const Token& tok = advance();
    return createASTNode(NodeType::Type, tok.lexeme, tok.line, tok.column);
}

ASTNode* Parser::parseVarDecl(bool expectSemicolon) {
    ASTNode* typeNode = parseValueType();
    if (!check(TokenType::IDENTIFIER)) {
        reportError(peek(), "Expected variable identifier after type '" + typeNode->lexeme + "'");
        deleteAST(typeNode);
        if (expectSemicolon) {
            synchronizeAfterStatementError();
        }
        return nullptr;
    }
    const Token& idTok = advance();
    return parseVarDeclWithHeader(typeNode, idTok, expectSemicolon);
}

ASTNode* Parser::parseVarDeclWithHeader(ASTNode* typeNode, const Token& idTok, bool expectSemicolon) {
    ASTNode* decl = createASTNode(NodeType::VarDecl, idTok.lexeme, typeNode->line, typeNode->column);
    addASTChild(decl, typeNode);

    if (match(TokenType::LBRACKET)) {
        if (check(TokenType::INTEGER_LITERAL)) {
            const Token& sizeTok = advance();
            ASTNode* sizeNode = createASTNode(NodeType::Literal, sizeTok.lexeme, sizeTok.line, sizeTok.column);
            addASTChild(typeNode, sizeNode);
        } else {
            reportError(peek(), "Expected integer literal for array size");
        }
        expect(TokenType::RBRACKET, "Expected ']' after array size");

        if (match(TokenType::ASSIGN)) {
            if (expect(TokenType::LBRACE, "Expected '{' for array initializer list")) {
                ASTNode* initList = parseInitList();
                addASTChild(decl, initList);
                expect(TokenType::RBRACE, "Expected '}' after array initializer list");
            }
        }
    } else if (match(TokenType::ASSIGN)) {
        ASTNode* initExpr = parseExpr();
        addASTChild(decl, initExpr);
    }

    if (expectSemicolon) {
        if (!expect(TokenType::SEMICOLON, "Expected ';' after variable declaration")) {
            synchronizeAfterStatementError();
        }
    }

    return decl;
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
    ASTNode* params = nullptr;
    if (isValueType(peek().type)) {
        params = parseParamList();
    } else {
        params = createASTNode(NodeType::ParamList, "", lparenTok.line, lparenTok.column);
    }
    addASTChild(func, params);

    if (!expect(TokenType::RPAREN, "Expected ')' after function parameter list")) {
        // Recover cleanly when body '{' immediately follows a missing ')'
        if (!check(TokenType::LBRACE)) {
            while (!isAtEnd() && !check(TokenType::RPAREN) && !check(TokenType::LBRACE)) {
                if (isTopDeclStart(peek().type)) {
                    return func;
                }
                advance();
            }
            match(TokenType::RPAREN);
        }
    }

    if (check(TokenType::LBRACE)) {
        ASTNode* body = parseBlock();
        addASTChild(func, body);
    } else {
        reportError(peek(), "Expected '{' for function body");
        synchronizeTopLevel();
    }

    return func;
}

ASTNode* Parser::parseParamList() {
    const Token& start = peek();
    ASTNode* list = createASTNode(NodeType::ParamList, "", start.line, start.column);
    addASTChild(list, parseParam());

    while (match(TokenType::COMMA)) {
        addASTChild(list, parseParam());
    }
    return list;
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

    while (match(TokenType::COMMA)) {
        addASTChild(list, parseExpr());
    }
    return list;
}

ASTNode* Parser::parseBlock() {
    const Token& lbrace = advance(); // LBRACE
    ASTNode* block = createASTNode(NodeType::Block, "{}", lbrace.line, lbrace.column);

    while (!isAtEnd() && !check(TokenType::RBRACE)) {
        const std::size_t before = current_;
        if (isBlockItemStart(peek().type)) {
            ASTNode* item = parseBlockItem();
            addASTChild(block, item);
        } else {
            reportError(peek(), "Unexpected token '" + peek().lexeme + "' in block");
            synchronizeBlock();
        }
        if (current_ == before) {
            advance();
        }
    }

    expect(TokenType::RBRACE, "Expected '}' at end of block");
    return block;
}

ASTNode* Parser::parseBlockItem() {
    if (isValueType(peek().type)) {
        return parseVarDecl(true);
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

    if (isExprStart(peek().type)) {
        addASTChild(stmt, parseExpr());
    }

    if (!expect(TokenType::SEMICOLON, "Expected ';' after return statement")) {
        synchronizeAfterStatementError();
    }
    return stmt;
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
    ASTNode* cond = parseExpr();
    addASTChild(stmt, cond);
    expect(TokenType::RPAREN, "Expected ')' after 'if' condition");

    addASTChild(stmt, parseIfBody());

    if (match(TokenType::ELSE)) {
        addASTChild(stmt, parseIfBody());
    }
    return stmt;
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

    // Slot 0: optional ForInit
    if (isForInitStart(peek().type)) {
        addASTChild(stmt, parseForInit());
    } else {
        addASTChild(stmt, createASTNode(NodeType::Empty, "", peek().line, peek().column));
    }
    expect(TokenType::SEMICOLON, "Expected ';' after 'for' initializer");

    // Slot 1: optional condition Expr
    if (isExprStart(peek().type)) {
        addASTChild(stmt, parseExpr());
    } else {
        addASTChild(stmt, createASTNode(NodeType::Empty, "", peek().line, peek().column));
    }
    expect(TokenType::SEMICOLON, "Expected ';' after 'for' condition");

    // Slot 2: optional post Expr
    if (isExprStart(peek().type)) {
        addASTChild(stmt, parseExpr());
    } else {
        addASTChild(stmt, createASTNode(NodeType::Empty, "", peek().line, peek().column));
    }
    expect(TokenType::RPAREN, "Expected ')' after 'for' clauses");

    // Slot 3: loop body Statement
    addASTChild(stmt, parseStatement());
    return stmt;
}

ASTNode* Parser::parseForInit() {
    if (isValueType(peek().type)) {
        return parseVarDecl(false);
    }
    return parseExpr();
}

ASTNode* Parser::parseExpr() {
    return parseAssignExpr();
}

ASTNode* Parser::parseAssignExpr() {
    ASTNode* lhs = parseOrExpr();
    if (match(TokenType::ASSIGN)) {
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
    return lhs;
}

template <typename NextFn, typename PredFn>
ASTNode* Parser::parseBinaryLevel(NextFn nextLevel, PredFn isOp) {
    ASTNode* left = (this->*nextLevel)();
    while (isOp(peek().type)) {
        const Token& op = advance();
        ASTNode* right = (this->*nextLevel)();
        ASTNode* bin = createASTNode(NodeType::BinaryExpr, op.lexeme, op.line, op.column);
        addASTChild(bin, left);
        addASTChild(bin, right);
        left = bin;
    }
    return left;
}

ASTNode* Parser::parseOrExpr() {
    return parseBinaryLevel(&Parser::parseAndExpr, [](TokenType t) {
        return t == TokenType::OR;
    });
}

ASTNode* Parser::parseAndExpr() {
    return parseBinaryLevel(&Parser::parseEqExpr, [](TokenType t) {
        return t == TokenType::AND;
    });
}

ASTNode* Parser::parseEqExpr() {
    return parseBinaryLevel(&Parser::parseRelExpr, [](TokenType t) {
        return t == TokenType::EQUAL || t == TokenType::NOT_EQUAL;
    });
}

ASTNode* Parser::parseRelExpr() {
    return parseBinaryLevel(&Parser::parseAddExpr, [](TokenType t) {
        return t == TokenType::LESS || t == TokenType::GREATER ||
               t == TokenType::LESS_EQUAL || t == TokenType::GREATER_EQUAL;
    });
}

ASTNode* Parser::parseAddExpr() {
    return parseBinaryLevel(&Parser::parseMulExpr, [](TokenType t) {
        return t == TokenType::PLUS || t == TokenType::MINUS;
    });
}

ASTNode* Parser::parseMulExpr() {
    return parseBinaryLevel(&Parser::parseUnaryExpr, [](TokenType t) {
        return t == TokenType::MULTIPLY || t == TokenType::DIVIDE || t == TokenType::MODULO;
    });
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
    ASTNode* expr = parsePrimary();
    while (match(TokenType::INCREMENT) || match(TokenType::DECREMENT)) {
        const Token& op = previous();
        ASTNode* post = createASTNode(NodeType::PostfixExpr, op.lexeme, op.line, op.column);
        addASTChild(post, expr);
        expr = post;
    }
    return expr;
}

ASTNode* Parser::parsePrimary() {
    if (match(TokenType::INTEGER_LITERAL) || match(TokenType::FLOAT_LITERAL) ||
        match(TokenType::TRUE) || match(TokenType::FALSE)) {
        const Token& lit = previous();
        return createASTNode(NodeType::Literal, lit.lexeme, lit.line, lit.column);
    }

    if (match(TokenType::IDENTIFIER)) {
        const Token& idTok = previous();

        if (match(TokenType::LPAREN)) {
            ASTNode* call = createASTNode(NodeType::CallExpr, idTok.lexeme, idTok.line, idTok.column);
            if (isExprStart(peek().type)) {
                parseArgList(call);
            }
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

    if (match(TokenType::LPAREN)) {
        ASTNode* inner = parseExpr();
        expect(TokenType::RPAREN, "Expected ')' after parenthesized expression");
        return inner;
    }

    const std::string found = isAtEnd() ? "<EOF>" : peek().lexeme;
    reportError(peek(), "Unexpected token '" + found + "'; expected an expression");
    return createASTNode(NodeType::Empty, "<error>", peek().line, peek().column);
}

ASTNode* Parser::parseLValue() {
    if (!check(TokenType::IDENTIFIER)) {
        reportError(peek(), "Expected identifier as increment/decrement operand");
        return createASTNode(NodeType::Empty, "<error>", peek().line, peek().column);
    }

    const Token& idTok = advance();
    if (match(TokenType::LBRACKET)) {
        ASTNode* access = createASTNode(NodeType::ArrayAccess, idTok.lexeme, idTok.line, idTok.column);
        addASTChild(access, parseExpr());
        expect(TokenType::RBRACKET, "Expected ']' after array index");
        return access;
    }

    return createASTNode(NodeType::Identifier, idTok.lexeme, idTok.line, idTok.column);
}

void Parser::parseArgList(ASTNode* callNode) {
    addASTChild(callNode, parseExpr());
    while (match(TokenType::COMMA)) {
        addASTChild(callNode, parseExpr());
    }
}

} // namespace minic

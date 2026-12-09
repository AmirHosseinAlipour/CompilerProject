#include "../include/AST.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"

#include <cstdlib>
#include <iostream>
#include <sstream>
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

ASTNode* parseSource(const std::string& source, std::vector<SyntaxError>* outErrors = nullptr) {
    Lexer lexer(source);
    std::vector<Token> tokens = lexer.tokenize();
    CHECK(!lexer.hasErrors());

    Parser parser(tokens);
    ASTNode* root = parser.parse();
    if (outErrors != nullptr) {
        *outErrors = parser.getErrors();
    }
    return root;
}

void testEmptyAndTopLevelDecls() {
    // Empty program is valid per Program ::= TopDeclList -> epsilon
    {
        std::vector<SyntaxError> errors;
        ASTNode* root = parseSource("", &errors);
        CHECK(root != nullptr);
        CHECK(errors.empty());
        CHECK(root->type == NodeType::Program);
        CHECK(root->children.empty());
        CHECK(root->dataType == DataType::UNKNOWN);
        deleteAST(root);
    }

    // Global scalar, initialized scalar, array, initialized array, const, functions
    const std::string src =
        "int g;\n"
        "float pi = 3.14;\n"
        "bool flags[4];\n"
        "int arr[3] = {1, 2, 3};\n"
        "final int MAX = 100;\n"
        "void logVal(int v) { print v; }\n"
        "int fact(int n) {\n"
        "    if (n <= 1) return 1;\n"
        "    else return n * fact(n - 1);\n"
        "}\n";

    std::vector<SyntaxError> errors;
    ASTNode* root = parseSource(src, &errors);
    CHECK(root != nullptr);
    CHECK(errors.empty());
    CHECK(root->type == NodeType::Program);
    CHECK(root->children.size() == 7);

    // 0: int g;
    ASTNode* gDecl = root->children[0];
    CHECK(gDecl->type == NodeType::VarDecl && gDecl->lexeme == "g");
    CHECK(gDecl->children.size() == 1);
    CHECK(gDecl->children[0]->type == NodeType::Type && gDecl->children[0]->lexeme == "int");
    CHECK(gDecl->children[0]->children.empty());

    // 1: float pi = 3.14;
    ASTNode* piDecl = root->children[1];
    CHECK(piDecl->type == NodeType::VarDecl && piDecl->lexeme == "pi");
    CHECK(piDecl->children.size() == 2);
    CHECK(piDecl->children[0]->type == NodeType::Type && piDecl->children[0]->lexeme == "float");
    CHECK(piDecl->children[1]->type == NodeType::Literal && piDecl->children[1]->lexeme == "3.14");

    // 2: bool flags[4];
    ASTNode* flagsDecl = root->children[2];
    CHECK(flagsDecl->type == NodeType::VarDecl && flagsDecl->lexeme == "flags");
    CHECK(flagsDecl->children.size() == 1);
    CHECK(flagsDecl->children[0]->type == NodeType::Type && flagsDecl->children[0]->lexeme == "bool");
    CHECK(flagsDecl->children[0]->children.size() == 1);
    CHECK(flagsDecl->children[0]->children[0]->type == NodeType::Literal);
    CHECK(flagsDecl->children[0]->children[0]->lexeme == "4");

    // 3: int arr[3] = {1, 2, 3};
    ASTNode* arrDecl = root->children[3];
    CHECK(arrDecl->type == NodeType::VarDecl && arrDecl->lexeme == "arr");
    CHECK(arrDecl->children.size() == 2);
    CHECK(arrDecl->children[0]->children.size() == 1);
    CHECK(arrDecl->children[0]->children[0]->lexeme == "3");
    CHECK(arrDecl->children[1]->type == NodeType::InitList);
    CHECK(arrDecl->children[1]->children.size() == 3);

    // 4: final int MAX = 100;
    ASTNode* maxDecl = root->children[4];
    CHECK(maxDecl->type == NodeType::ConstDecl && maxDecl->lexeme == "MAX");
    CHECK(maxDecl->children.size() == 2);
    CHECK(maxDecl->children[0]->type == NodeType::Type && maxDecl->children[0]->lexeme == "int");
    CHECK(maxDecl->children[1]->type == NodeType::Literal && maxDecl->children[1]->lexeme == "100");

    // 5: void logVal(int v) { print v; }
    ASTNode* logFunc = root->children[5];
    CHECK(logFunc->type == NodeType::FunctionDecl && logFunc->lexeme == "logVal");
    CHECK(logFunc->children.size() == 3);
    CHECK(logFunc->children[0]->type == NodeType::Type && logFunc->children[0]->lexeme == "void");
    CHECK(logFunc->children[1]->type == NodeType::ParamList && logFunc->children[1]->children.size() == 1);
    CHECK(logFunc->children[1]->children[0]->type == NodeType::Param);
    CHECK(logFunc->children[1]->children[0]->lexeme == "v");
    CHECK(logFunc->children[2]->type == NodeType::Block);
    CHECK(logFunc->children[2]->children[0]->type == NodeType::PrintStmt);

    // 6: int fact(int n) ...
    ASTNode* factFunc = root->children[6];
    CHECK(factFunc->type == NodeType::FunctionDecl && factFunc->lexeme == "fact");
    ASTNode* factBlock = factFunc->children[2];
    CHECK(factBlock->children.size() == 1);
    ASTNode* ifNode = factBlock->children[0];
    CHECK(ifNode->type == NodeType::IfStmt && ifNode->children.size() == 3);
    CHECK(ifNode->children[1]->type == NodeType::ReturnStmt);
    CHECK(ifNode->children[2]->type == NodeType::ReturnStmt);
    ASTNode* mulNode = ifNode->children[2]->children[0];
    CHECK(mulNode->type == NodeType::BinaryExpr && mulNode->lexeme == "*");
    CHECK(mulNode->children[1]->type == NodeType::CallExpr && mulNode->children[1]->lexeme == "fact");

    // Verify printAST produces non-empty formatted output
    std::ostringstream oss;
    printAST(root, oss);
    const std::string printed = oss.str();
    CHECK(printed.find("Program") != std::string::npos);
    CHECK(printed.find("FunctionDecl \"fact\"") != std::string::npos);
    CHECK(printed.find("type: UNKNOWN") != std::string::npos);

    deleteAST(root);
    deleteAST(nullptr);
}

void testStatementsAndLoops() {
    const std::string src =
        "int main() {\n"
        "    int x = 0;\n"
        "    int a[5];\n"
        "    a[0] = 10;\n"
        "    x = a[0];\n"
        "    while (x > 0) {\n"
        "        if (x == 5) break;\n"
        "        else { x--; continue; }\n"
        "    }\n"
        "    for (int i = 0; i < 5; i = i + 1) print i;\n"
        "    for (; x < 10; ) x++;\n"
        "    for (;;) { return 0; }\n"
        "    return;\n"
        "}\n";

    std::vector<SyntaxError> errors;
    ASTNode* root = parseSource(src, &errors);
    CHECK(root != nullptr);
    CHECK(errors.empty());

    ASTNode* block = root->children[0]->children[2];
    CHECK(block->children.size() == 9);
    CHECK(block->children[0]->type == NodeType::VarDecl);
    CHECK(block->children[1]->type == NodeType::VarDecl);

    // a[0] = 10;
    ASTNode* assignArr = block->children[2];
    CHECK(assignArr->type == NodeType::AssignStmt && assignArr->lexeme == "=");
    CHECK(assignArr->children[0]->type == NodeType::ArrayAccess && assignArr->children[0]->lexeme == "a");
    CHECK(assignArr->children[1]->type == NodeType::Literal && assignArr->children[1]->lexeme == "10");

    // x = a[0];
    ASTNode* assignScalar = block->children[3];
    CHECK(assignScalar->type == NodeType::AssignStmt);
    CHECK(assignScalar->children[0]->type == NodeType::Identifier && assignScalar->children[0]->lexeme == "x");
    CHECK(assignScalar->children[1]->type == NodeType::ArrayAccess && assignScalar->children[1]->lexeme == "a");

    // while (...) { if ... else ... }
    ASTNode* whileNode = block->children[4];
    CHECK(whileNode->type == NodeType::WhileStmt);
    ASTNode* whileBody = whileNode->children[1];
    ASTNode* ifNode = whileBody->children[0];
    CHECK(ifNode->children[1]->type == NodeType::BreakStmt);
    ASTNode* elseBlock = ifNode->children[2];
    CHECK(elseBlock->type == NodeType::Block);
    CHECK(elseBlock->children[0]->type == NodeType::ExprStmt);
    CHECK(elseBlock->children[0]->children[0]->type == NodeType::PostfixExpr);
    CHECK(elseBlock->children[1]->type == NodeType::ContinueStmt);

    // for (int i = 0; i < 5; i = i + 1) print i;
    ASTNode* for1 = block->children[5];
    CHECK(for1->type == NodeType::ForStmt && for1->children.size() == 4);
    CHECK(for1->children[0]->type == NodeType::VarDecl);
    CHECK(for1->children[1]->type == NodeType::BinaryExpr);
    CHECK(for1->children[2]->type == NodeType::AssignStmt);
    CHECK(for1->children[3]->type == NodeType::PrintStmt);

    // for (; x < 10; ) x++;
    ASTNode* for2 = block->children[6];
    CHECK(for2->children[0]->type == NodeType::Empty);
    CHECK(for2->children[1]->type == NodeType::BinaryExpr);
    CHECK(for2->children[2]->type == NodeType::Empty);
    CHECK(for2->children[3]->type == NodeType::ExprStmt);

    // for (;;) { return 0; }
    ASTNode* for3 = block->children[7];
    CHECK(for3->children[0]->type == NodeType::Empty);
    CHECK(for3->children[1]->type == NodeType::Empty);
    CHECK(for3->children[2]->type == NodeType::Empty);
    CHECK(for3->children[3]->type == NodeType::Block);

    // return;
    ASTNode* retVoid = block->children[8];
    CHECK(retVoid->type == NodeType::ReturnStmt && retVoid->children.empty());

    deleteAST(root);
}

void testOperatorPrecedenceAndAssociativity() {
    const std::string src =
        "void f() {\n"
        "    int x;\n"
        "    int y;\n"
        "    int a[2];\n"
        "    x = y = 1 + 2 * 3;\n"
        "    x = 1 - 2 - 3;\n"
        "    x = (1 + 2) * 3;\n"
        "    bool b = true or false and 1 == 2 < 3 + 4 * -x++;\n"
        "    x = ++a[0] + x+++y;\n"
        "    b = not !b;\n"
        "}\n";

    std::vector<SyntaxError> errors;
    ASTNode* root = parseSource(src, &errors);
    CHECK(root != nullptr);
    CHECK(errors.empty());

    ASTNode* stmts = root->children[0]->children[2];

    // x = y = 1 + 2 * 3; -> AssignStmt(=, x, AssignStmt(=, y, +(1, *(2, 3))))
    ASTNode* s1 = stmts->children[3];
    CHECK(s1->type == NodeType::AssignStmt);
    CHECK(s1->children[1]->type == NodeType::AssignStmt);
    ASTNode* addNode = s1->children[1]->children[1];
    CHECK(addNode->type == NodeType::BinaryExpr && addNode->lexeme == "+");
    CHECK(addNode->children[0]->lexeme == "1");
    CHECK(addNode->children[1]->type == NodeType::BinaryExpr && addNode->children[1]->lexeme == "*");

    // x = 1 - 2 - 3; -> -(-(1, 2), 3)
    ASTNode* s2 = stmts->children[4];
    ASTNode* subOuter = s2->children[1];
    CHECK(subOuter->type == NodeType::BinaryExpr && subOuter->lexeme == "-");
    CHECK(subOuter->children[0]->type == NodeType::BinaryExpr && subOuter->children[0]->lexeme == "-");
    CHECK(subOuter->children[1]->lexeme == "3");

    // x = (1 + 2) * 3; -> *(+(1, 2), 3)
    ASTNode* s3 = stmts->children[5];
    ASTNode* mulNode = s3->children[1];
    CHECK(mulNode->type == NodeType::BinaryExpr && mulNode->lexeme == "*");
    CHECK(mulNode->children[0]->type == NodeType::BinaryExpr && mulNode->children[0]->lexeme == "+");
    CHECK(mulNode->children[1]->lexeme == "3");

    // bool b = true or false and 1 == 2 < 3 + 4 * -x++;
    ASTNode* bDecl = stmts->children[6];
    ASTNode* orNode = bDecl->children[1];
    CHECK(orNode->type == NodeType::BinaryExpr && orNode->lexeme == "or");
    ASTNode* andNode = orNode->children[1];
    CHECK(andNode->type == NodeType::BinaryExpr && andNode->lexeme == "and");
    ASTNode* eqNode = andNode->children[1];
    CHECK(eqNode->type == NodeType::BinaryExpr && eqNode->lexeme == "==");
    ASTNode* relNode = eqNode->children[1];
    CHECK(relNode->type == NodeType::BinaryExpr && relNode->lexeme == "<");
    ASTNode* add2 = relNode->children[1];
    CHECK(add2->type == NodeType::BinaryExpr && add2->lexeme == "+");
    ASTNode* mul2 = add2->children[1];
    CHECK(mul2->type == NodeType::BinaryExpr && mul2->lexeme == "*");
    ASTNode* negNode = mul2->children[1];
    CHECK(negNode->type == NodeType::UnaryExpr && negNode->lexeme == "-");
    ASTNode* postNode = negNode->children[0];
    CHECK(postNode->type == NodeType::PostfixExpr && postNode->lexeme == "++");

    // x = ++a[0] + x+++y; -> +(+(++a[0], x++), y)
    ASTNode* s5 = stmts->children[7];
    ASTNode* topPlus = s5->children[1];
    CHECK(topPlus->type == NodeType::BinaryExpr && topPlus->lexeme == "+");
    CHECK(topPlus->children[1]->type == NodeType::Identifier && topPlus->children[1]->lexeme == "y");
    ASTNode* leftPlus = topPlus->children[0];
    CHECK(leftPlus->type == NodeType::BinaryExpr && leftPlus->lexeme == "+");
    CHECK(leftPlus->children[0]->type == NodeType::UnaryExpr && leftPlus->children[0]->lexeme == "++");
    CHECK(leftPlus->children[0]->children[0]->type == NodeType::ArrayAccess);
    CHECK(leftPlus->children[1]->type == NodeType::PostfixExpr && leftPlus->children[1]->lexeme == "++");

    // b = not !b;
    ASTNode* s6 = stmts->children[8];
    CHECK(s6->children[1]->type == NodeType::UnaryExpr && s6->children[1]->lexeme == "not");
    CHECK(s6->children[1]->children[0]->type == NodeType::UnaryExpr && s6->children[1]->children[0]->lexeme == "!");

    deleteAST(root);
}

void testGrammarSpecificRejections() {
    const std::vector<std::string> invalidPrograms = {
        "void f() { if (true) if (false) print 1; else print 2; }", // dangling else rejected by IfBody
        "void f() { if (true) while (false) print 1; }",            // while not allowed in IfBody without {}
        "void x;",                                                  // void variable disallowed
        "int a[-1];",                                               // array size must be INTEGER_LITERAL
        "int a[3] = {};",                                           // InitList cannot be empty
        "final int a;",                                             // ConstDecl requires = Expr
        "void f() { ++5; }",                                        // ++ requires LValue
        "void f() { ++(x); }",                                      // ++ requires LValue, not parenthesized
        "void f() { for (final int i = 0; i < 3; i++) {} }",        // final disallowed in ForInit
        "void f() { f()[0]; }"                                      // subscript after call disallowed in Primary
    };

    for (const std::string& bad : invalidPrograms) {
        std::vector<SyntaxError> errors;
        ASTNode* root = parseSource(bad, &errors);
        CHECK(root == nullptr);
        CHECK(!errors.empty());
    }
}

void testMultiErrorRecoveryAndEdgeCases() {
    // Multiple syntax errors across top-level and inside block in one pass
    const std::string broken =
        "int a = 10\n"              // 1: missing ';' before next top-level decl (line 2 col 1)
        "int b = 20;\n"
        "badToken;\n"               // 2: unexpected top-level decl (line 3 col 1)
        "int main() {\n"
        "    int x = ;\n"           // 3: missing expr (line 5 col 13)
        "    if (x > 0 {\n"         // 4: missing ')' before '{' (line 6 col 15)
        "        print 1\n"         // 5: missing ';' before '}' (line 8 col 5)
        "    }\n"
        "    return 0;\n"
        "}\n";

    std::vector<SyntaxError> errors;
    ASTNode* root = parseSource(broken, &errors);
    CHECK(root == nullptr);
    CHECK(errors.size() == 5);
    CHECK(errors[0].line == 2 && errors[0].column == 1);
    CHECK(errors[1].line == 3 && errors[1].column == 1);
    CHECK(errors[2].line == 5 && errors[2].column == 13);
    CHECK(errors[3].line == 6 && errors[3].column == 15);
    CHECK(errors[4].line == 8 && errors[4].column == 5);

    // Non-swallowing recovery when top-level decl misses '(' before next top-level decl
    {
        std::vector<SyntaxError> err2;
        ASTNode* r2 = parseSource("int foo\nint bar() { return 1; }", &err2);
        CHECK(r2 == nullptr);
        CHECK(err2.size() == 1);
        CHECK(err2[0].line == 2 && err2[0].column == 1);
    }

    // Calling parse() twice on same Parser instance is idempotent
    {
        Lexer lexer("int x = 1; int f(int a) { return a + 1; }");
        Parser parser(lexer.tokenize());
        ASTNode* r1 = parser.parse();
        CHECK(r1 != nullptr && !parser.hasErrors());
        deleteAST(r1);

        ASTNode* r2 = parser.parse();
        CHECK(r2 != nullptr && !parser.hasErrors());
        deleteAST(r2);
    }

    // Defensive handling of empty vector or vector without END_OF_FILE
    {
        Parser emptyParser(std::vector<Token>{});
        ASTNode* rEmpty = emptyParser.parse();
        CHECK(rEmpty != nullptr && rEmpty->children.empty());
        deleteAST(rEmpty);

        std::vector<Token> noEof = {
            {TokenType::INT, "int", 1, 1},
            {TokenType::IDENTIFIER, "x", 1, 5},
            {TokenType::SEMICOLON, ";", 1, 6}
        };
        Parser pNoEof(noEof);
        ASTNode* rNoEof = pNoEof.parse();
        CHECK(rNoEof != nullptr && !pNoEof.hasErrors());
        CHECK(rNoEof->children.size() == 1 && rNoEof->children[0]->type == NodeType::VarDecl);
        deleteAST(rNoEof);
    }

    // SimpleStmt if-else, 0-param void func, multi-param func
    {
        const std::string valid =
            "void nop() {}\n"
            "int sum3(int a, int b, float c) { if (a > 0) return a; else return b; }\n";
        std::vector<SyntaxError> err;
        ASTNode* rValid = parseSource(valid, &err);
        CHECK(rValid != nullptr && err.empty());
        CHECK(rValid->children.size() == 2);
        CHECK(rValid->children[0]->children[1]->children.empty()); // 0 params
        CHECK(rValid->children[1]->children[1]->children.size() == 3); // 3 params
        deleteAST(rValid);
    }

    // Unclosed block at EOF and missing '(' / ')' inside calls and control statements
    {
        std::vector<SyntaxError> errUnclosed;
        ASTNode* rUnclosed = parseSource("int main() { int x = 1;", &errUnclosed);
        CHECK(rUnclosed == nullptr && errUnclosed.size() == 1);

        std::vector<SyntaxError> errCall;
        ASTNode* rCall = parseSource("void f() { if x > 0) f(1, 2; }", &errCall);
        CHECK(rCall == nullptr && errCall.size() == 2);
    }
}

} // namespace

int main() {
    testEmptyAndTopLevelDecls();
    testStatementsAndLoops();
    testOperatorPrecedenceAndAssociativity();
    testGrammarSpecificRejections();
    testMultiErrorRecoveryAndEdgeCases();

    std::cout << "All MiniC Parser tests passed (" << g_checksRun << " assertions)!\n";
    return 0;
}

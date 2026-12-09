#include "../include/AST.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"
#include "../include/SemanticAnalyzer.h"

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

ASTNode* buildAST(const std::string& source) {
    Lexer lexer(source);
    std::vector<Token> tokens = lexer.tokenize();
    CHECK(!lexer.hasErrors());
    Parser parser(tokens);
    ASTNode* root = parser.parse();
    CHECK(!parser.hasErrors());
    CHECK(root != nullptr);
    return root;
}

bool hasErrorType(const std::vector<SemanticError>& errors, SemanticErrorType type) {
    for (const auto& err : errors) {
        if (err.type == type) {
            return true;
        }
    }
    return false;
}

void expectSemanticFailure(const std::string& source, SemanticErrorType expectedType) {
    ASTNode* root = buildAST(source);
    SemanticAnalyzer analyzer;
    bool ok = analyzer.analyze(root);
    if (ok || !hasErrorType(analyzer.getErrors(), expectedType)) {
        std::cerr << "Expected semantic error [" << semanticErrorTypeToString(expectedType)
                  << "] for source:\n" << source << "\nGot " << analyzer.getErrors().size()
                  << " error(s):\n";
        for (const auto& e : analyzer.getErrors()) {
            std::cerr << "  @" << e.line << ":" << e.column << " "
                      << semanticErrorTypeToString(e.type) << ": " << e.message << "\n";
        }
        deleteAST(root);
        std::exit(1);
    }
    deleteAST(root);
}

void testSymbolTableDirect() {
    SymbolTable table;
    CHECK(table.currentScopeLevel() == 0);
    CHECK(table.scopeCount() == 1);

    Symbol g;
    g.name = "x";
    g.dataType = DataType::INT;
    g.kind = SymbolKind::VARIABLE;
    CHECK(table.declare(g));
    CHECK(!table.declare(g)); // Redeclaration in global scope fails
    CHECK(table.lookup("x") != nullptr && table.lookup("x")->scopeLevel == 0);

    table.enterScope();
    CHECK(table.currentScopeLevel() == 1);
    CHECK(table.lookup("x") != nullptr); // Sees outer x
    CHECK(table.lookupCurrentScope("x") == nullptr);

    Symbol innerX;
    innerX.name = "x";
    innerX.dataType = DataType::FLOAT;
    innerX.kind = SymbolKind::VARIABLE;
    CHECK(table.declare(innerX)); // Shadowing allowed
    CHECK(table.lookup("x")->dataType == DataType::FLOAT);
    CHECK(table.lookup("x")->scopeLevel == 1);

    Symbol localY;
    localY.name = "y";
    localY.dataType = DataType::BOOL;
    localY.kind = SymbolKind::VARIABLE;
    CHECK(table.declare(localY));

    table.exitScope();
    CHECK(table.currentScopeLevel() == 0);
    CHECK(table.lookup("x")->dataType == DataType::INT);
    CHECK(table.lookup("y") == nullptr); // Removed on exitScope

    // Guard against popping global scope
    table.exitScope();
    CHECK(table.currentScopeLevel() == 0);
    CHECK(table.lookup("x") != nullptr);
}

void testPdfSection13SemanticRules() {
    // 1. bool x = 1;
    expectSemanticFailure("void f() { bool x = 1; }", SemanticErrorType::TYPE_MISMATCH);

    // 2. int x = 2 < 3;
    expectSemanticFailure("void f() { int x = 2 < 3; }", SemanticErrorType::TYPE_MISMATCH);

    // 3. bool b = true; int y = b + 1;
    expectSemanticFailure("void f() { bool b = true; int y = b + 1; }", SemanticErrorType::TYPE_MISMATCH);

    // 4. if (1) { ... }
    expectSemanticFailure("void f() { if (1) { print 1; } }", SemanticErrorType::INVALID_CONDITION_TYPE);

    // 5. while (x) { ... } where x is int
    expectSemanticFailure("void f() { int x = 1; while (x) { x--; } }", SemanticErrorType::INVALID_CONDITION_TYPE);

    // 6. final int x = 10; x = 20;
    expectSemanticFailure("void f() { final int x = 10; x = 20; }", SemanticErrorType::CONST_REASSIGNMENT);

    // 7. int a[10]; a[1.5] = 2;
    expectSemanticFailure("void f() { int a[10]; a[1.5] = 2; }", SemanticErrorType::INVALID_ARRAY_ACCESS);

    // 8. int f(int a) { ... } and f(true);
    expectSemanticFailure("int f(int a) { return a; } void main() { f(true); }", SemanticErrorType::TYPE_MISMATCH);

    // 9. void f() { ... return 1; }
    expectSemanticFailure("void f() { return 1; }", SemanticErrorType::INVALID_RETURN);

    // 10. int f() { ... return; }
    expectSemanticFailure("int f() { return; }", SemanticErrorType::INVALID_RETURN);
}

void testValidProgramAndAnnotatedAST() {
    const std::string valid =
        "final int LIMIT = 10;\n"
        "int globalCount = 0;\n"
        "float ratio = 2;\n"
        "int nums[3] = {1, 2, 3};\n"
        "bool flags[2] = {true, false};\n"
        "\n"
        "int fact(int n) {\n"
        "    if (n <= 1) return 1;\n"
        "    else return n * fact(n - 1);\n"
        "}\n"
        "\n"
        "float compute(int a, float b) {\n"
        "    int globalCount = a;\n" // Shadows globalCount
        "    {\n"
        "        float globalCount = b + 1;\n" // Shadows param/local globalCount
        "        print globalCount;\n"
        "    }\n"
        "    for (int i = 0; i < 3; i++) {\n"
        "        if (i == 1) continue;\n"
        "        nums[i] = nums[i] + globalCount;\n"
        "        if (nums[i] > LIMIT) break;\n"
        "    }\n"
        "    for (int i = 0; i < 2; ++i) {\n" // Reuse 'i' after previous for-scope exited
        "        if (flags[i] and not false) print i;\n"
        "    }\n"
        "    return a + b;\n"
        "}\n"
        "\n"
        "void main() {\n"
        "    int r = fact(4);\n"
        "    float res = compute(r, 1.5);\n"
        "    print res;\n"
        "}\n";

    ASTNode* root = buildAST(valid);
    SemanticAnalyzer analyzer;
    bool ok = analyzer.analyze(root);
    if (!ok) {
        for (const auto& e : analyzer.getErrors()) {
            std::cerr << "Unexpected error @" << e.line << ":" << e.column << ": " << e.message << "\n";
        }
    }
    CHECK(ok);
    CHECK(!analyzer.hasErrors());
    CHECK(analyzer.getErrors().empty());

    // Global scope should remain at level 0 and contain top-level declarations
    CHECK(analyzer.getSymbolTable().currentScopeLevel() == 0);
    CHECK(analyzer.getSymbolTable().lookup("LIMIT") != nullptr);
    CHECK(analyzer.getSymbolTable().lookup("LIMIT")->isConst);
    CHECK(analyzer.getSymbolTable().lookup("LIMIT")->initialValue == "10");
    CHECK(analyzer.getSymbolTable().lookup("nums") != nullptr);
    CHECK(analyzer.getSymbolTable().lookup("nums")->isArray);
    CHECK(analyzer.getSymbolTable().lookup("nums")->arraySize == 3);
    CHECK(analyzer.getSymbolTable().lookup("i") == nullptr); // Local for-loop var popped

    // Verify Annotated AST DataType fields across nodes
    CHECK(root->dataType == DataType::VOID);
    CHECK(root->children[0]->dataType == DataType::INT);   // LIMIT
    CHECK(root->children[2]->dataType == DataType::FLOAT); // ratio
    CHECK(root->children[3]->dataType == DataType::INT);   // nums
    CHECK(root->children[4]->dataType == DataType::BOOL);  // flags
    CHECK(root->children[5]->dataType == DataType::INT);   // fact

    // Check compute function return expression `a + b` is annotated FLOAT (int + float promotion)
    ASTNode* computeFunc = root->children[6];
    CHECK(computeFunc->dataType == DataType::FLOAT);
    ASTNode* computeBlock = computeFunc->children[2];
    ASTNode* returnStmt = computeBlock->children[4];
    CHECK(returnStmt->type == NodeType::ReturnStmt);
    CHECK(returnStmt->dataType == DataType::FLOAT);
    CHECK(returnStmt->children[0]->type == NodeType::BinaryExpr);
    CHECK(returnStmt->children[0]->dataType == DataType::FLOAT);

    // Check main(): `int r = fact(4);` and `float res = compute(r, 1.5);`
    ASTNode* mainFunc = root->children[7];
    CHECK(mainFunc->dataType == DataType::VOID);
    ASTNode* mainBlock = mainFunc->children[2];
    ASTNode* rDecl = mainBlock->children[0];
    CHECK(rDecl->dataType == DataType::INT);
    CHECK(rDecl->children[1]->type == NodeType::CallExpr);
    CHECK(rDecl->children[1]->dataType == DataType::INT);
    ASTNode* resDecl = mainBlock->children[1];
    CHECK(resDecl->dataType == DataType::FLOAT);
    CHECK(resDecl->children[1]->type == NodeType::CallExpr);
    CHECK(resDecl->children[1]->dataType == DataType::FLOAT);

    // Verify idempotency of analyze()
    CHECK(analyzer.analyze(root));
    CHECK(analyzer.getErrors().empty());

    deleteAST(root);
}

void testScopingAndAdditionalErrors() {
    // Undeclared variable & use before declaration & self-initialization
    expectSemanticFailure("void f() { print x; }", SemanticErrorType::UNDECLARED_IDENTIFIER);
    expectSemanticFailure("void f() { x = 1; int x = 2; }", SemanticErrorType::UNDECLARED_IDENTIFIER);
    expectSemanticFailure("void f() { int x = x + 1; }", SemanticErrorType::UNDECLARED_IDENTIFIER);
    expectSemanticFailure("void f() { { int x = 1; } print x; }", SemanticErrorType::UNDECLARED_IDENTIFIER);
    expectSemanticFailure("void f() { for (int i = 0; i < 3; i++) {} print i; }", SemanticErrorType::UNDECLARED_IDENTIFIER);

    // Redeclaration: same block, duplicate params, param redeclared in function body block
    expectSemanticFailure("void f() { int x = 1; int x = 2; }", SemanticErrorType::REDECLARATION);
    expectSemanticFailure("void f(int a, int a) {}", SemanticErrorType::REDECLARATION);
    expectSemanticFailure("void f(int a) { int a = 1; }", SemanticErrorType::REDECLARATION);
    expectSemanticFailure("int f() { return 1; } int f() { return 2; }", SemanticErrorType::REDECLARATION);

    // Function calls: undeclared, non-callable, arg count mismatch, arg type mismatch, void misuse
    expectSemanticFailure("void f() { foo(); }", SemanticErrorType::UNDECLARED_FUNCTION);
    expectSemanticFailure("void f() { int x = 1; x(); }", SemanticErrorType::NOT_CALLABLE);
    expectSemanticFailure("int add(int a, int b) { return a + b; } void f() { add(1); }", SemanticErrorType::ARGUMENT_COUNT_MISMATCH);
    expectSemanticFailure("void g() {} void f() { int x = g(); }", SemanticErrorType::TYPE_MISMATCH);
    expectSemanticFailure("void g() {} void f() { print g(); }", SemanticErrorType::TYPE_MISMATCH);
    expectSemanticFailure("void g() {} void f() { int x = g; }", SemanticErrorType::TYPE_MISMATCH);

    // Narrowing float -> int disallowed
    expectSemanticFailure("void f() { int x = 1.5; }", SemanticErrorType::TYPE_MISMATCH);

    // Arrays: invalid size, excess initializers, bad init element, non-array indexing, unindexed array
    expectSemanticFailure("void f() { int a[0]; }", SemanticErrorType::INVALID_ARRAY_ACCESS);
    expectSemanticFailure("void f() { int a[2] = {1, 2, 3}; }", SemanticErrorType::INVALID_ARRAY_ACCESS);
    expectSemanticFailure("void f() { int a[2] = {1, true}; }", SemanticErrorType::TYPE_MISMATCH);
    expectSemanticFailure("void f() { int x = 5; x[0] = 1; }", SemanticErrorType::INVALID_ARRAY_ACCESS);
    expectSemanticFailure("void f() { int a[3]; int x = a; }", SemanticErrorType::INVALID_ARRAY_ACCESS);
    expectSemanticFailure("void f() { int a[3]; a = 1; }", SemanticErrorType::INVALID_ARRAY_ACCESS);

    // L-values, constants, increment/decrement
    expectSemanticFailure("void f() { 1 + 2 = 3; }", SemanticErrorType::INVALID_LVALUE);
    expectSemanticFailure("void f() { 5++; }", SemanticErrorType::INVALID_LVALUE);
    expectSemanticFailure("void f() { int x = 1; (x++)++; }", SemanticErrorType::INVALID_LVALUE);
    expectSemanticFailure("void f() { final int c = 5; ++c; }", SemanticErrorType::CONST_REASSIGNMENT);
    expectSemanticFailure("void f() { bool b = true; b++; }", SemanticErrorType::TYPE_MISMATCH);

    // Operators: %, ==, logical, unary, for condition
    expectSemanticFailure("void f() { float x = 5.0 % 2; }", SemanticErrorType::TYPE_MISMATCH);
    expectSemanticFailure("void f() { bool b = (1 == true); }", SemanticErrorType::TYPE_MISMATCH);
    expectSemanticFailure("void f() { bool b = (1 and true); }", SemanticErrorType::TYPE_MISMATCH);
    expectSemanticFailure("void f() { int x = not 1; }", SemanticErrorType::TYPE_MISMATCH);
    expectSemanticFailure("void f() { int x = -true; }", SemanticErrorType::TYPE_MISMATCH);
    expectSemanticFailure("void f() { for (int i = 0; i; i++) {} }", SemanticErrorType::INVALID_CONDITION_TYPE);

    // Control flow: break/continue outside loop, non-void function without return
    expectSemanticFailure("void f() { break; }", SemanticErrorType::INVALID_CONTROL_FLOW);
    expectSemanticFailure("void f() { continue; }", SemanticErrorType::INVALID_CONTROL_FLOW);
    expectSemanticFailure("int f() { int x = 1; }", SemanticErrorType::INVALID_RETURN);

    // Null AST guard
    {
        SemanticAnalyzer analyzer;
        CHECK(!analyzer.analyze(nullptr));
    }

    // Multiple semantic errors collected in a single pass
    {
        const std::string multiErr =
            "void f() {\n"
            "    bool x = 1;\n"
            "    final int c = 5;\n"
            "    c = 6;\n"
            "    if (10) break;\n"
            "    print unknownVar;\n"
            "}\n";
        ASTNode* root = buildAST(multiErr);
        SemanticAnalyzer analyzer;
        CHECK(!analyzer.analyze(root));
        CHECK(analyzer.getErrors().size() == 5);
        deleteAST(root);
    }
}

} // namespace

int main() {
    testSymbolTableDirect();
    testPdfSection13SemanticRules();
    testValidProgramAndAnnotatedAST();
    testScopingAndAdditionalErrors();

    std::cout << "All MiniC Semantic Analyzer tests passed (" << g_checksRun << " assertions)!\n";
    return 0;
}

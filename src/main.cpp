#include "../include/AST.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"
#include "../include/SemanticAnalyzer.h"

#include <cstddef>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace minic;

namespace {

enum class StageOutcome {
    SUCCESS,
    LEXICAL_ERROR,
    SYNTAX_ERROR,
    SEMANTIC_ERROR,
    IO_ERROR
};

const char* outcomeToString(StageOutcome outcome) {
    switch (outcome) {
        case StageOutcome::SUCCESS:        return "SUCCESS";
        case StageOutcome::LEXICAL_ERROR:  return "LEXICAL_ERROR";
        case StageOutcome::SYNTAX_ERROR:   return "SYNTAX_ERROR";
        case StageOutcome::SEMANTIC_ERROR: return "SEMANTIC_ERROR";
        case StageOutcome::IO_ERROR:       return "IO_ERROR";
    }
    return "UNKNOWN";
}

bool readSourceFile(const std::string& path, std::string& outSource, std::string& resolvedPath) {
    const std::string candidates[] = {path, "../" + path};
    for (const std::string& candidate : candidates) {
        std::ifstream file(candidate.c_str(), std::ios::binary);
        if (file.is_open()) {
            std::ostringstream buffer;
            buffer << file.rdbuf();
            outSource = buffer.str();
            // Strip optional UTF-8 BOM if present
            if (outSource.size() >= 3 &&
                static_cast<unsigned char>(outSource[0]) == 0xEF &&
                static_cast<unsigned char>(outSource[1]) == 0xBB &&
                static_cast<unsigned char>(outSource[2]) == 0xBF) {
                outSource.erase(0, 3);
            }
            resolvedPath = candidate;
            return true;
        }
    }
    return false;
}

std::string lowerTypeName(DataType type) {
    switch (type) {
        case DataType::INT:     return "int";
        case DataType::BOOL:    return "bool";
        case DataType::FLOAT:   return "float";
        case DataType::VOID:    return "void";
        case DataType::UNKNOWN: return "unknown";
    }
    return "unknown";
}

std::string formatSymbolType(const Symbol& sym) {
    if (sym.kind == SymbolKind::FUNCTION) {
        std::string sig = lowerTypeName(sym.dataType) + "(";
        for (std::size_t i = 0; i < sym.paramTypes.size(); ++i) {
            if (i > 0) {
                sig += ", ";
            }
            sig += lowerTypeName(sym.paramTypes[i]);
        }
        sig += ")";
        return sig;
    }

    std::string base = lowerTypeName(sym.dataType);
    if (sym.isConst) {
        return "final " + base;
    }
    if (sym.isArray) {
        return base + "[" + std::to_string(sym.arraySize) + "]";
    }
    return base;
}

std::string formatScopeLabel(int scopeLevel) {
    if (scopeLevel == 0) {
        return "Global";
    }
    return "Local (S" + std::to_string(scopeLevel) + ")";
}

std::string formatEntityName(SymbolKind kind) {
    switch (kind) {
        case SymbolKind::FUNCTION:  return "Function";
        case SymbolKind::VARIABLE:  return "Variable";
        case SymbolKind::CONSTANT:  return "Constant";
        case SymbolKind::PARAMETER: return "Parameter";
    }
    return "Unknown";
}

void printSymbolTableReport(const std::vector<Symbol>& symbols, std::ostream& out) {
    out << "[SYMBOL TABLE]\n\n";
    if (symbols.empty()) {
        out << "(empty)\n\n";
        return;
    }

    out << std::left
        << std::setw(14) << "Name"
        << std::setw(20) << "Type"
        << std::setw(14) << "Scope"
        << std::setw(12) << "Entity"
        << "Initial\n";
    out << "--------------------------------------------------------------------\n";
    for (const Symbol& sym : symbols) {
        out << std::left
            << std::setw(14) << sym.name
            << std::setw(20) << formatSymbolType(sym)
            << std::setw(14) << formatScopeLabel(sym.scopeLevel)
            << std::setw(12) << formatEntityName(sym.kind)
            << (sym.hasInitialValue ? sym.initialValue : "-") << "\n";
    }
    out << "\n";
}

StageOutcome compileSource(const std::string& source,
                           std::ostream& out,
                           bool showTokens,
                           std::size_t* outLexErrors = nullptr,
                           std::size_t* outSynErrors = nullptr,
                           std::size_t* outSemErrors = nullptr) {
    out << "MINIC COMPILER - PHASE 1\n\n";

    // 1. Lexical Analysis
    Lexer lexer(source);
    std::vector<Token> tokens = lexer.tokenize();
    const std::size_t tokenCount = tokens.empty() ? 0 : tokens.size() - 1; // Exclude END_OF_FILE
    const std::size_t lexErrCount = lexer.getErrors().size();
    if (outLexErrors != nullptr) *outLexErrors = lexErrCount;

    out << "[LEXICAL ANALYSIS]\n";
    out << "Tokens generated: " << tokenCount << "\n";
    out << "Lexical errors: " << lexErrCount << "\n";

    if (showTokens) {
        out << "Tokens:\n";
        for (const Token& tok : tokens) {
            out << "  <" << tokenTypeToString(tok.type) << ", \"" << tok.lexeme
                << "\"> @" << tok.line << ":" << tok.column << "\n";
        }
    }

    if (lexer.hasErrors()) {
        out << "Status: FAILED\n\n";
        for (const LexicalError& err : lexer.getErrors()) {
            out << "ERROR at line " << err.line << ", column " << err.column
                << " [" << lexicalErrorTypeToString(err.type) << "]:\n"
                << "  " << err.message << "\n";
        }
        out << "\n[FINAL RESULT]\n"
            << "COMPILATION FAILED\n"
            << "Annotated AST not generated due to lexical errors.\n";
        return StageOutcome::LEXICAL_ERROR;
    }
    out << "Status: PASSED\n\n";

    // 2. Syntax Analysis
    Parser parser(tokens);
    ASTNode* root = parser.parse();
    const std::size_t synErrCount = parser.getErrors().size();
    if (outSynErrors != nullptr) *outSynErrors = synErrCount;

    out << "[SYNTAX ANALYSIS]\n";
    if (parser.hasErrors() || root == nullptr) {
        out << "Syntax errors: " << synErrCount << "\n";
        out << "Status: FAILED\n\n";
        for (const SyntaxError& err : parser.getErrors()) {
            out << "ERROR at line " << err.line << ", column " << err.column
                << " [" << err.type << "]:\n"
                << "  " << err.message << " (Found: '" << err.lexeme << "')\n";
        }
        out << "\n[FINAL RESULT]\n"
            << "COMPILATION FAILED\n"
            << "Annotated AST not generated due to syntax errors.\n";
        deleteAST(root);
        return StageOutcome::SYNTAX_ERROR;
    }
    out << "Parsing completed successfully.\n";
    out << "Syntax errors: 0\n";
    out << "Status: PASSED\n\n";

    // 3. Semantic Analysis & AST Annotation
    SemanticAnalyzer analyzer;
    const bool semOk = analyzer.analyze(root);
    const std::size_t semErrCount = analyzer.getErrors().size();
    if (outSemErrors != nullptr) *outSemErrors = semErrCount;

    if (!semOk || analyzer.hasErrors()) {
        out << "[SEMANTIC ANALYSIS]\n";
        out << "Semantic errors: " << semErrCount << "\n";
        out << "Status: FAILED\n\n";
        for (const SemanticError& err : analyzer.getErrors()) {
            out << "ERROR at line " << err.line << ", column " << err.column
                << " [" << semanticErrorTypeToString(err.type) << "]:\n"
                << "  " << err.message << "\n";
        }
        out << "\n[FINAL RESULT]\n"
            << "COMPILATION FAILED\n"
            << "Annotated AST not generated as a valid final output because semantic errors exist.\n";
        deleteAST(root);
        return StageOutcome::SEMANTIC_ERROR;
    }

    out << "[ABSTRACT SYNTAX TREE]\n\n";
    printAST(root, out, 0);
    out << "\n";

    printSymbolTableReport(analyzer.getDeclaredSymbols(), out);

    out << "[SEMANTIC ANALYSIS]\n";
    out << "Type checking completed.\n";
    out << "Semantic errors: 0\n";
    out << "Status: PASSED\n\n";

    out << "[FINAL RESULT]\n";
    out << "COMPILATION SUCCESSFUL\n";
    out << "Annotated AST generated successfully.\n";

    deleteAST(root);
    return StageOutcome::SUCCESS;
}

struct SuiteTestCase {
    int id;
    const char* title;
    const char* path;
    StageOutcome expected;
};

int runPhase1TestSuite(bool verbose) {
    const SuiteTestCase cases[] = {
        // Section 1: Valid Test Cases
        {1,  "Basic variable declarations & arithmetic", "tests/valid/test01_basic.mc",                  StageOutcome::SUCCESS},
        {2,  "Boolean expressions & conditions",         "tests/valid/test02_boolean.mc",                StageOutcome::SUCCESS},
        {3,  "Arrays & array initialization",            "tests/valid/test03_arrays.mc",                 StageOutcome::SUCCESS},
        {4,  "Functions & recursion",                    "tests/valid/test04_recursion.mc",              StageOutcome::SUCCESS},
        {5,  "Nested scopes & shadowing",                "tests/valid/test05_scopes.mc",                 StageOutcome::SUCCESS},
        {6,  "For and while loops",                      "tests/valid/test06_loops.mc",                  StageOutcome::SUCCESS},
        {7,  "Constants, continue and break",            "tests/valid/test07_constants.mc",              StageOutcome::SUCCESS},
        // Section 2: Syntax Error Test Cases
        {8,  "Missing semicolon",                        "tests/syntax_errors/test08_missing_semicolon.mc",   StageOutcome::SYNTAX_ERROR},
        {9,  "Missing closing parenthesis",              "tests/syntax_errors/test09_missing_parenthesis.mc", StageOutcome::SYNTAX_ERROR},
        {10, "Invalid expression",                       "tests/syntax_errors/test10_invalid_expression.mc",  StageOutcome::SYNTAX_ERROR},
        {11, "Invalid function declaration",             "tests/syntax_errors/test11_invalid_function.mc",    StageOutcome::SYNTAX_ERROR},
        // Section 3: Lexical & Comment Test Cases
        {12, "Invalid character",                        "tests/lexical_errors/test12_invalid_character.mc",  StageOutcome::LEXICAL_ERROR},
        {13, "Malformed numeric / invalid declaration",  "tests/lexical_errors/test13_invalid_identifier.mc", StageOutcome::SYNTAX_ERROR},
        {14, "Single-line & multi-line comments",        "tests/valid/test14_comments.mc",               StageOutcome::SUCCESS},
        // Section 4: Semantic Error Test Cases
        {15, "Type mismatch",                            "tests/semantic_errors/test15_type_mismatch.mc",          StageOutcome::SEMANTIC_ERROR},
        {16, "Undefined variable",                       "tests/semantic_errors/test16_undefined_variable.mc",     StageOutcome::SEMANTIC_ERROR},
        {17, "Redeclaration in the same scope",          "tests/semantic_errors/test17_redeclaration.mc",          StageOutcome::SEMANTIC_ERROR},
        {18, "Assignment to a constant",                 "tests/semantic_errors/test18_constant_assignment.mc",    StageOutcome::SEMANTIC_ERROR},
        {19, "Incorrect function argument types",        "tests/semantic_errors/test19_argument_type.mc",          StageOutcome::SEMANTIC_ERROR},
        {20, "Incorrect return type",                    "tests/semantic_errors/test20_return_type.mc",            StageOutcome::SEMANTIC_ERROR},
        {21, "Invalid if condition",                     "tests/semantic_errors/test21_invalid_condition.mc",      StageOutcome::SEMANTIC_ERROR},
        {22, "Invalid array index",                      "tests/semantic_errors/test22_array_index.mc",            StageOutcome::SEMANTIC_ERROR},
        {23, "Invalid return in void function",          "tests/semantic_errors/test23_void_return.mc",            StageOutcome::SEMANTIC_ERROR},
        // Section 5: Advanced Semantic Test Cases
        {24, "Variable shadowing",                       "tests/valid/test24_shadowing.mc",              StageOutcome::SUCCESS},
        {25, "Using variable before declaration",        "tests/semantic_errors/test25_use_before_declaration.mc", StageOutcome::SEMANTIC_ERROR},
        {26, "Wrong number of function arguments",       "tests/semantic_errors/test26_argument_count.mc",         StageOutcome::SEMANTIC_ERROR},
        {27, "Invalid arithmetic operation",             "tests/semantic_errors/test27_invalid_arithmetic.mc",     StageOutcome::SEMANTIC_ERROR},
        {28, "Invalid use of void function",             "tests/semantic_errors/test28_void_usage.mc",             StageOutcome::SEMANTIC_ERROR}
    };

    const std::size_t total = sizeof(cases) / sizeof(cases[0]);
    std::size_t passed = 0;

    std::cout << "============================================================\n";
    std::cout << "MINIC COMPILER - PHASE 1 COMPLETE TEST SUITE (" << total << " CASES)\n";
    std::cout << "============================================================\n\n";

    for (std::size_t i = 0; i < total; ++i) {
        const SuiteTestCase& tc = cases[i];
        std::string source;
        std::string resolved;
        if (!readSourceFile(tc.path, source, resolved)) {
            std::cout << "[FAIL] Test " << std::setw(2) << tc.id << " - " << tc.title
                      << " (could not open '" << tc.path << "')\n";
            continue;
        }

        std::ostringstream report;
        std::size_t lexErr = 0;
        std::size_t synErr = 0;
        std::size_t semErr = 0;
        const StageOutcome actual = compileSource(source, report, false, &lexErr, &synErr, &semErr);
        const bool ok = (actual == tc.expected);
        if (ok) {
            ++passed;
        }

        std::cout << (ok ? "[PASS] " : "[FAIL] ")
                  << "Test " << std::right << std::setw(2) << tc.id << " | "
                  << std::left << std::setw(40) << tc.title << " | "
                  << "Expected: " << std::setw(14) << outcomeToString(tc.expected)
                  << " | Got: " << std::setw(14) << outcomeToString(actual)
                  << " (L:" << lexErr << " Sy:" << synErr << " Se:" << semErr << ")\n";

        if (verbose || !ok) {
            std::cout << "------------------------------------------------------------\n";
            std::cout << "File: " << resolved << "\n\n";
            std::cout << report.str();
            std::cout << "------------------------------------------------------------\n\n";
        }
    }

    std::cout << "\nSummary: " << passed << " / " << total << " test cases passed.\n";
    std::cout << "Tip: pass a file path to compile a single file (e.g., minic tests/valid/test01_basic.mc)\n";
    return (passed == total) ? 0 : 1;
}

void printUsage(const char* progName) {
    std::cout << "MiniC Compiler - Phase 1 Front End\n"
              << "Usage:\n"
              << "  " << progName << "                     Run all 28 Phase 1 suite test cases\n"
              << "  " << progName << " --suite [--verbose] Run all 28 test cases (with full output)\n"
              << "  " << progName << " <file.mc> [--tokens] Compile a single MiniC source file\n"
              << "  " << progName << " --help              Show this help message\n";
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc <= 1) {
        return runPhase1TestSuite(false);
    }

    bool suiteMode = false;
    bool verbose = false;
    bool showTokens = false;
    std::string inputPath;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--suite") {
            suiteMode = true;
        } else if (arg == "--verbose" || arg == "-v") {
            verbose = true;
        } else if (arg == "--tokens" || arg == "-t") {
            showTokens = true;
        } else if (arg.size() > 0 && arg[0] != '-') {
            inputPath = arg;
        } else {
            std::cerr << "Unknown option: " << arg << "\n";
            printUsage(argv[0]);
            return 1;
        }
    }

    if (suiteMode || inputPath.empty()) {
        return runPhase1TestSuite(verbose);
    }

    std::string source;
    std::string resolved;
    if (!readSourceFile(inputPath, source, resolved)) {
        std::cerr << "Error: unable to open input file '" << inputPath << "'\n";
        return 1;
    }

    const StageOutcome outcome = compileSource(source, std::cout, showTokens);
    return (outcome == StageOutcome::SUCCESS) ? 0 : 1;
}

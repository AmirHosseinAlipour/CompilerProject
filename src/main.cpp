#include<bits/stdc++.h>
#include "Lexer.h"

using namespace std;
using namespace minic;

int main() {
    ifstream file("include/input.mc");

    stringstream buffer;
    buffer << file.rdbuf();

    string source = buffer.str();

    Lexer lexer(source);
    vector<Token> tokens = lexer.tokenize();

    if(lexer.hasErrors()) {
        const vector<LexicalError>& errors = lexer.getErrors();
        for(const auto& e: errors) {
            cout<<"error at line "<<e.line<<" col: "<<e.column<<" "<<lexicalErrorTypeToString(e.type)<<endl;
        }
    }
    for(Token t : tokens) {
        cout<<"<" << tokenTypeToString(t.type) << "," << t.lexeme << "> ";
    }
    cout<<endl;
    return 0;
}
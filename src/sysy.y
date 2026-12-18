// Bison 在编译时会同时生成两个文件——sysy.tab.cpp（实现文件）和 sysy.tab.hpp（头文件）
// 写在 %code requires 里的代码，会被 Bison 原封不动地放进 sysy.tab.hpp 头文件里
%code requires{
    #include <memory>
    #include <string>
}

// 这里面的代码会被 Bison 原封不动地拷贝到 sysy.tab.cpp 文件的顶部
%{
    
#include <iostream>
#include <memory>
#include <string>

//声明lexer函数和错误处理函数
int yylex();
void yyerror(std::unique_ptr<std::string> &ast , const char *s);
using namespace std;

%}

// 定义 parser 函数和错误处理函数的附加参数
%parse-param {std::unique_ptr<std::string> &ast }

// yylval 的定义, 我们把它定义成了一个联合体 (union)
%union{
    std::string *str_val;
    int int_val;
}

// lexer 返回的所有 token 种类的声明
// 注意 IDENT 和 INT_CONST 会返回 token 的值, 分别对str_val 和 int_val
%token INT RETURN
%token <str_val> IDENT
%token <int_val> INT_CONST

// 非终结符的类型定义
%type <str_val> FuncDef FuncType Block Stmt Number

%%

// 开始符
// CompUnit : FuncDef：表示 CompUnit 由一个 FuncDef 组成（Bison 里用冒号 : 代替::=，结尾必须加分号 ;）。
// { ... }（叫语义动作）：表示“每当 Bison 成功匹配完这条规则后，就执行大括号里的 C++ 代码”。
// $1：指的是规则冒号右边第 1 个符号的返回值——这里第 1 个符号就是 FuncDef。因为前面 %type 声明了它是 std::string *，所以 $1 就是一个指向解析好的函数字符串的指针。
// 这行代码把 FuncDef 返回的裸指针 $1 交给 unique_ptr 接管（以后自动释放内存），并赋值给 ast。这行代码把 FuncDef 返回的裸指针 $1 交给 unique_ptr 接管（以后自动释放内存），并赋值给 ast。
// 因为 CompUnit 是整个程序的顶层开始符，它执行完，整个 yyparse(ast) 就结束了，main.cpp 里也就能拿到最终的 ast 结果了。
CompUnit
    : FuncDef{
        ast = unique_ptr<string>($1);
    }
    ;

// 解析函数定义
// Bison 会从左到右给冒号右边的每一个符号按顺序编号
// $1 = FuncType $2 = IDENT 、、、
// 大括号里面的动作代码：$1、$2、$5 都是 std::string * 裸指针。这里用 unique_ptr 把它们接管过来
// $$ 代表冒号左边那个非终结符（FuncDef）自己的返回值。
// *type、*ident、*block 是对智能指针解引用，取出里面的字符串内容，把它们拼成类似 "int main() { return 0; }" 的新字符串。
// new string(...) 在堆上创建一个新的字符串指针赋给 $$，传给上一层规则
FuncDef
  : FuncType IDENT '(' ')' Block {
    auto type = unique_ptr<string>($1);
    auto ident = unique_ptr<string>($2);
    auto block = unique_ptr<string>($5);
    $$ = new string(*type + " " + *ident + "() " + *block);
  }
  ;

// 解析函数返回类型 int 的规则
// 语法分析器遇到词法分析器传过来的 INT 这个 Token ， 就认为匹配到了一个 FuncType
// 前面用 %type <str_val> FuncType 声明了它的返回值类型是 std::string *，而且 INT 本身没有携带任何值，我们直接在堆上新建一个内容为 "int" 的字符串指针，赋给 $$
FuncType
    : INT {
        $$ = new string("int");
    }
    ;

// 解析函数体代码块
// 用智能指针接管 Stmt 传上来的字符串指针（$2），取出 Stmt 的内容，在两边手动加上 "{ " 和 " }"，拼成一个新的字符串，赋给$$
Block
    : '{' Stmt '}' {
        auto stmt = unique_ptr<string>($2);
        $$ = new string("{ " + *stmt + " }");
    }
    ;

// 解析 return 语句
// 用智能指针接管 Number 传上来的字符串指针 , 取出 Number 的内容，在前面加上 "return "、后面加上 ";"，拼成类似 "return 0;" 的字符串，赋给 $$
Stmt
    : RETURN Number ';'{
        auto number = unique_ptr<string>($2);
        $$ = new string("return " + *number + ";");
    }
    ;

// 解析整数常量
// 前面声明了 %token <int_val> INT_CONST，所以这里的 $1 已经是一个实打实的 int 整数了（不是字符串指针），不需要再用 unique_ptr 去接管释放内存。
// 调用 C++ 标准库函数，把这个 int 整数转成对应的 std::string 字符串 , 在堆上新建一个 std::string * 指针赋给 $$
Number
    : INT_CONST {
        $$ = new string(to_string($1));
    }
    ;

%%

// 定义错误处理函数
void yyerror(unique_ptr<string> &ast , const char *s){
    cerr << "error: " << s << endl;
}

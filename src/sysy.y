// Bison 在编译时会同时生成两个文件——sysy.tab.cpp（实现文件）和 sysy.tab.hpp（头文件）
// 写在 %code requires 里的代码，会被 Bison 原封不动地放进 sysy.tab.hpp 头文件里
%code requires{
    #include <memory>
    #include <string>
    #include "ast.hpp"
}

// 这里面的代码会被 Bison 原封不动地拷贝到 sysy.tab.cpp 文件的顶部
%{
    
#include <iostream>
#include <memory>
#include <string>
#include "ast.hpp"

//声明lexer函数和错误处理函数
int yylex();
void yyerror(std::unique_ptr<BaseAST> &ast , const char *s);
using namespace std;

%}

// 定义 parser 函数和错误处理函数的附加参数，设置为BaseAST
%parse-param {std::unique_ptr<BaseAST> &ast }

// yylval 的定义, 我们把它定义成了一个联合体 (union)
%union{
    std::string *str_val;
    int int_val;
    char char_val; // 用来接收Op
    BaseAST *ast_val;
}

// lexer 返回的所有 token 种类的声明
// 注意 IDENT 和 INT_CONST 会返回 token 的值, 分别对str_val 和 int_val
%token INT RETURN LE GE EQ NE LAND LOR
%token <str_val> IDENT
%token <int_val> INT_CONST

// 非终结符的类型定义
%type <ast_val> FuncDef FuncType Block Stmt Exp PrimaryExp UnaryExp AddExp MulExp RelExp EqExp LAndExp LOrExp
%type <int_val> Number
%type <char_val> UnaryOp AddOp MulOp

%%

// 开始符
// CompUnit : FuncDef：表示 CompUnit 由一个 FuncDef 组成（Bison 里用冒号 : 代替::=，结尾必须加分号 ;）。
// { ... }（叫语义动作）：表示“每当 Bison 成功匹配完这条规则后，就执行大括号里的 C++ 代码”。
// $1：指的是规则冒号右边第 1 个符号的返回值——这里第 1 个符号就是 FuncDef。因为前面 %type 声明了它是 BaseAST *，所以 $1 是一个指向 FuncDefAST 的基类指针。
// 这几行代码创建 CompUnitAST 根节点，用 unique_ptr<BaseAST> 接管 $1 存入 func_def，再通过 move 移交给输出参数 ast。
// 因为 CompUnit 是整个程序的顶层开始符，它执行完，整个 yyparse(ast) 就结束了，main.cpp 里也就能拿到最终的 ast 结果了。
CompUnit
    : FuncDef{
        auto comp_unit = make_unique<CompUnitAST>();
        comp_unit->func_def = unique_ptr<BaseAST>($1);
        ast = std::move(comp_unit);
    }
    ;

// 解析函数定义
// Bison 会从左到右给冒号右边的每一个符号按顺序编号
// $1 = FuncType $2 = IDENT 、、、
// 大括号里面的动作代码：$1、$5 是 BaseAST * 裸指针，$2 是 std::string * 裸指针，分别用 unique_ptr 接管以防内存泄漏。
// $$ 代表冒号左边那个非终结符（FuncDef）自己的返回值。
// 在堆上新建 FuncDefAST 节点，填入 func_type、ident（解引用拷贝字符串后立即释放临时指针）和 block，再赋给 $$ 传给上一层规则。
FuncDef
  : FuncType IDENT '(' ')' Block {
    auto ast = new FuncDefAST();
    ast->func_type = unique_ptr<BaseAST>($1);
    ast->ident = *unique_ptr<string>($2);
    ast->block = unique_ptr<BaseAST>($5);
    $$ = ast;
  }
  ;

// 解析函数返回类型 int 的规则
// 语法分析器遇到词法分析器传过来的 INT 这个 Token ， 就认为匹配到了一个 FuncType
// 前面用 %type <ast_val> FuncType 声明了它的返回值类型是 BaseAST *，这里新建 FuncTypeAST 节点，将 type 设为 "int" 后赋给 $$。
FuncType
    : INT {
        auto ast = new FuncTypeAST();
        ast->type = "int";
        $$ = ast;
    }
    ;

// 解析函数体代码块
// 新建 BlockAST 节点，用 unique_ptr<BaseAST> 接管 Stmt 传上来的指针（$2）存入 stmt，再赋给 $$。
Block
    : '{' Stmt '}' {
        auto ast = new BlockAST();
        ast->stmt = unique_ptr<BaseAST>($2);
        $$ = ast;
    }
    ;

// 解析 return 语句
// 新建 StmtAST 节点，更新number为expt，再将节点指针赋给 $$。
Stmt
    : RETURN Exp ';'{
        auto ast = new StmtAST();
        ast->exp = std::unique_ptr<BaseAST>($2);
        $$ = ast;
    }
    ;

// Exp::= LOrExp;
Exp
    : LOrExp {
        auto ast = new ExpAST();
        ast->lor_exp = std::unique_ptr<BaseAST>($1);
        $$ = ast;
    }
    ;

LOrExp
    : LAndExp {
        auto ast = new LOrExpAST();
        ast->land_exp = std::unique_ptr<BaseAST>($1);
        $$ = ast;
    }
    | LOrExp LOR LAndExp {
        auto ast = new LOrExpAST();
        ast->lor_exp = std::unique_ptr<BaseAST>($1);
        ast->land_exp = std::unique_ptr<BaseAST>($3);
        $$ = ast;
    }
    ;

LAndExp
    : EqExp {
        auto ast = new LAndExpAST();
        ast->eq_exp = std::unique_ptr<BaseAST>($1);
        $$ = ast;
    }
    | LAndExp LAND EqExp {
        auto ast = new LAndExpAST();
        ast->land_exp = std::unique_ptr<BaseAST>($1);
        ast->eq_exp = std::unique_ptr<BaseAST>($3);
        $$ = ast;
    }
    ;

EqExp
    : RelExp {
        auto ast = new EqExpAST();
        ast->rel_exp = std::unique_ptr<BaseAST>($1);
        $$ = ast;
    }
    | EqExp EQ RelExp {
        auto ast = new EqExpAST();
        ast->eq_exp = std::unique_ptr<BaseAST>($1);
        ast->op = "==";
        ast->rel_exp = std::unique_ptr<BaseAST>($3);
        $$ = ast;
    }
    | EqExp NE RelExp {
        auto ast = new EqExpAST();
        ast->eq_exp = std::unique_ptr<BaseAST>($1);
        ast->op = "!=";
        ast->rel_exp = std::unique_ptr<BaseAST>($3);
        $$ = ast;
    }
    ;

RelExp
    : AddExp {
        auto ast = new RelExpAST();
        ast->add_exp = std::unique_ptr<BaseAST>($1);
        $$ = ast;
    }
    | RelExp '<' AddExp {
        auto ast = new RelExpAST();
        ast->rel_exp = std::unique_ptr<BaseAST>($1);
        ast->op = "<";
        ast->add_exp = std::unique_ptr<BaseAST>($3);
        $$ = ast;
    }
    | RelExp '>' AddExp {
        auto ast = new RelExpAST();
        ast->rel_exp = std::unique_ptr<BaseAST>($1);
        ast->op = ">";
        ast->add_exp = std::unique_ptr<BaseAST>($3);
        $$ = ast;
    }
    | RelExp LE AddExp {
        auto ast = new RelExpAST();
        ast->rel_exp = std::unique_ptr<BaseAST>($1);
        ast->op = "<=";
        ast->add_exp = std::unique_ptr<BaseAST>($3);
        $$ = ast;
    }
    | RelExp GE AddExp {
        auto ast = new RelExpAST();
        ast->rel_exp = std::unique_ptr<BaseAST>($1);
        ast->op = ">=";
        ast->add_exp = std::unique_ptr<BaseAST>($3);
        $$ = ast;
    }
    ;

AddExp
    : MulExp {
        auto ast = new AddExpAST();
        ast->mul_exp = std::unique_ptr<BaseAST>($1);
        $$ = ast;
    }
    | AddExp AddOp MulExp {
        auto ast = new AddExpAST();
        ast->add_exp = unique_ptr<BaseAST>($1);
        ast->op = $2;
        ast->mul_exp = unique_ptr<BaseAST>($3);
        $$ = ast;
    }
    ;

AddOp
    : '+' {$$ = '+';}
    | '-' {$$ = '-';}
    ;

MulExp
    : UnaryExp {
        auto ast = new MulExpAST();
        ast->unary_exp = std::unique_ptr<BaseAST>($1);
        $$ = ast;
    }
    | MulExp MulOp UnaryExp {
        auto ast = new MulExpAST();
        ast->mul_exp = std::unique_ptr<BaseAST>($1);
        ast->op = $2;
        ast->unary_exp = std::unique_ptr<BaseAST>($3);
        $$ = ast;
    }
    ;

MulOp
    : '*' { $$ = '*'; }
    | '/' { $$ = '/'; }
    | '%' { $$ = '%'; }
    ;

UnaryExp
    : PrimaryExp {
        auto ast = new UnaryExpAST();
        ast->primary_exp = std::unique_ptr<BaseAST>($1);
        $$ = ast;
    }
    | UnaryOp UnaryExp {
        auto ast = new UnaryExpAST();
        ast->unary_op = $1;
        ast->unary_exp = std::unique_ptr<BaseAST>($2);
        $$ = ast;
    }
    ;

UnaryOp
    : '+' { $$ = '+'; }
    | '-' { $$ = '-'; }
    | '!' { $$ = '!'; }
    ;

PrimaryExp
    : '(' Exp ')' {
        auto ast = new PrimaryExpAST();
        ast->exp = std::unique_ptr<BaseAST> ($2);
        $$ = ast;
    }
    | Number {
        auto ast = new PrimaryExpAST();
        ast->number = $1;
        $$ = ast;
    }
    ;

// 解析整数常量
// 前面声明了 %token <int_val> INT_CONST，所以这里的 $1 已经是一个实打实的 int 整数了（不是字符串指针），不需要再用 unique_ptr 去接管释放内存。
// 前面声明了 %type <int_val> Number，所以直接把 int 类型的 $1 赋给 $$ 即可。
Number
    : INT_CONST {
        $$ = $1;
    }
    ;

%%

// 定义错误处理函数
void yyerror(unique_ptr<BaseAST> &ast , const char *s){
    cerr << "error: " << s << endl;
}

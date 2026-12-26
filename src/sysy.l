/* 
Flex 词法分析器 结构非常固定，由两个 %% 切成三段：配置与定义区、规则区、（可选的）用户代码区。

配置、头文件与正则宏定义
Flex 默认在读到文件末尾时，会去调用一个叫 yywrap() 的函数（用来问“还有下一个文件要读吗？”）
Flex 默认会生成 unput() 和 input() 两个辅助函数，但我们这里用不到
*/

%option noyywrap
%option nounput
%option noinput

/* %{ ... %}（原样拷贝到生成的 C++ 文件开头） */

%{
#include <cstdlib>  // 提供 strtol() 函数
#include <string>   // 提供 std::string
#include "sysy.tab.hpp" // // Bison 生成的头文件！
using namespace std;
%}

/* 正则表达式起别名（宏定义） */
/*
[ ... ]：字符集，匹配中括号里的任意一个字符
+：前面的东西至少出现 1 次
*：前面的东西可以出现 0 次或多次
.：匹配除换行符 \n 之外的任意单个字符
*/

/* 空白符和注释 */
WhiteSpace      [ \t\n\r]+
LineComment     "//".*
BlockComment    "/*"([^*]|\*+[^*/])*\*+"/"

/* 标识符 */
Identifier  [a-zA-Z_][a-zA-Z0-9_]*

/* 整数字面量 */
Decimal     [1-9][0-9]*
Octal       0[0-7]*
Hexadecimal 0[xX][0-9a-fA-F]+

%%
    /* 这里每一行的格式都是：正则表达式 { 匹配成功后执行的 C++ 代码 }。 */
{WhiteSpace}    {/* 忽略，不做任何操作 */}
{LineComment}   {/* 忽略，不做任何操作 */}
{BlockComment}  {/* 忽略，不做任何操作 */}

"int"           { return INT; }
"return"        { return RETURN; }

    /* yytext：Flex 内置的全局变量（char*），里面存着刚刚匹配到的那段原始字符串 把字符串存进 yylval 联合体，交给后面的 Bison 去取 */
{Identifier}    { yylval.str_val = new string(yytext); return IDENT; }

{Decimal}       { yylval.int_val = strtol(yytext , nullptr , 0); return INT_CONST; }
{Octal}         { yylval.int_val = strtol(yytext , nullptr , 0); return INT_CONST; }
{Hexadecimal}         { yylval.int_val = strtol(yytext , nullptr , 0); return INT_CONST; }

"<="            {return LE;}
">="            {return GE;}
"=="            {return EQ;}
"!="            {return NE;}
"&&"            {return LAND;}
"||"            {return LOR;}


    /* 在正则里匹配任意单个字符 */
. { return yytext[0]; }

%%
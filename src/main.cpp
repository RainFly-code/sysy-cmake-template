#include <cassert>  // 提供assert断言宏，检查条件是否成立
#include <cstdio>   // 提供C语言的文件操作函数
#include <fstream>
#include <memory>  // 提供智能指针std::unique_ptr
#include <string>  // 提供字符串类 std::string

#include "ast.hpp"  // 引入自定义的 AST 节点定义

using namespace std;

// 声明 lexer 的输入, 以及 parser 函数
// extern意思是“这个变量/函数不是在这个文件里定义的，在别的文件里
// 解析函数 0 代表成功，非 0 代表语法错
extern FILE *yyin;
extern int yyparse(unique_ptr<BaseAST> &ast);

// argc：命令行参数的总个数；argv：存放每个参数字符串的数组。

int main(int argc, const char *argv[]) {
  // 解析命令行参数
  // compiler 模式 输入文件 -o 输出文件
  assert(argc == 5);
  auto mode = argv[1];
  auto input = argv[2];
  auto output = argv[4];

  // 以只读模式（"r"）打开输入文件, 并且指定 lexer 在解析的时候读取这个文件
  yyin = fopen(input, "r");
  // 检查文件是否成功打开
  assert(yyin);

  // 调用 parser 函数, parser 函数会进一步调用 lexer 解析输入文件的
  unique_ptr<BaseAST> ast;
  auto ret = yyparse(ast);
  // !ret 就是检查 ret == 0，一旦有语法错误（ret != 0）就在这里停下来报错
  assert(!ret);

  // 当命令行参数指定为 -koopa 模式时，把解析出来的抽象语法树（AST）输出到一个文件里
  if (string(mode) == "-koopa") {
    ofstream out(output);
    ast->Dump(out);
    out.close();
  }
  return 0;
}

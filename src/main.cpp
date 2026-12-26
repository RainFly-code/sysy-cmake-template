#include <cassert>  // 提供assert断言宏，检查条件是否成立
#include <cstdio>   // 提供C语言的文件操作函数
#include <fstream>
#include <memory>  // 提供智能指针std::unique_ptr
#include <ostream>
#include <sstream>  // 用来把 IR 文本先接到内存字符串里
#include <string>   // 提供字符串类 std::string
#include <unordered_map>

#include "ast.hpp"  // 引入自定义的 AST 节点定义
#include "koopa.h"  // libkoopa 的 C 接口头文件
                    //
// 声明 lexer 的输入, 以及 parser 函数
// extern意思是“这个变量/函数不是在这个文件里定义的，在别的文件里
// 解析函数 0 代表成功，非 0 代表语法错
extern FILE *yyin;
extern int yyparse(std::unique_ptr<BaseAST> &ast);

// 函数声明
void Visit(const koopa_raw_program_t &progrma, std::ostream &os);
void Visit(const koopa_raw_slice_t &slice, std::ostream &os);
void Visit(const koopa_raw_function_t &func, std::ostream &os);
void Visit(const koopa_raw_basic_block_t &bb, std::ostream &os);
void Visit(const koopa_raw_value_t &value, std::ostream &os);

// 记录每条指令的结果存在哪个寄存器里
static std::unordered_map<koopa_raw_value_t, std::string> reg_map;
static int reg_id = 0;

// 分配一个临时寄存器
std::string AllocReg() {
  std::string reg = "t" + std::to_string(reg_id % 7);
  reg_id++;
  return reg;
}

// 辅助函数，把一个koopa_raw_value_t的值加载到指定的目标寄存器dst里
void LoadValue(const koopa_raw_value_t &val, const std::string &dst, std::ostream &os) {
  if (val->kind.tag == KOOPA_RVT_INTEGER) {
    // 如果是整数常量，直接用li
    os << "  li " << dst << ", " << val->kind.data.integer.value << "\n";
  } else {
    // 如果是前面指令算出来的临时变量，从reg_map里找它的寄存器，然后mv
    std::string src_reg = reg_map.at(val);
    if (src_reg != dst) {
      os << "  mv " << dst << ", " << src_reg << "\n";
    }
  }
}

// 1.访问 raw progrma
void Visit(const koopa_raw_program_t &program, std::ostream &os) {
  // 执行一些其他的必要操作
  // 访问一些全局变量
  Visit(program.values, os);
  // 访问所有函数
  Visit(program.funcs, os);
}

// 2.访问raw slice（万能指针数组）
void Visit(const koopa_raw_slice_t &slice, std::ostream &os) {
  for (size_t i = 0; i < slice.len; i++) {
    auto ptr = slice.buffer[i];
    // 根据slice的kind决定将ptr视为何种元素
    switch (slice.kind) {
      case KOOPA_RSIK_FUNCTION:
        Visit(reinterpret_cast<koopa_raw_function_t>(ptr), os);
        break;
      case KOOPA_RSIK_BASIC_BLOCK:
        Visit(reinterpret_cast<koopa_raw_basic_block_t>(ptr), os);
        break;
      case KOOPA_RSIK_VALUE:
        Visit(reinterpret_cast<koopa_raw_value_t>(ptr), os);
        break;
      default:
        // 我们暂时不会遇到其他内容，先不做处理
        assert(false);
    };
  }
}

// 3.访问函数
void Visit(const koopa_raw_function_t &func, std::ostream &os) {
  // func->name是"@main"，去掉开头的@，才是合法的RISC-V标签main
  os << " .text\n";
  os << " .globl " << (func->name + 1) << "\n";
  os << (func->name + 1) << ":\n";
  // 访问所有基本块
  Visit(func->bbs, os);
}

// 4.访问基本块
void Visit(const koopa_raw_basic_block_t &bb, std::ostream &os) {
  // 当前只有一个&entry块，直接访问其中的所有指令
  Visit(bb->insts, os);
}

// 5.访问指令（value）
void Visit(const koopa_raw_value_t &value, std::ostream &os) {
  const auto &kind = value->kind;
  switch (kind.tag) {
    case KOOPA_RVT_RETURN: {
      // 处理return指令，返回值放在kind.data.ret.value里
      koopa_raw_value_t ret_value = kind.data.ret.value;
      if (ret_value != nullptr) {
        // 无论是整数常量6，还是临时变量%1，统一加载到a0
        LoadValue(ret_value, "a0", os);
      }
      os << "  ret\n";
      break;
    }
    case KOOPA_RVT_BINARY: {
      const auto &binary = kind.data.binary;
      // 1.分配一个寄存器用来存放这条指令的结果
      std::string res_reg = AllocReg();
      reg_map[value] = res_reg;

      // 2.把左右操作数分别加载出来
      // 为了不和寄存器冲突，临时借用或先load
      std::string lhs_reg = "t5";
      std::string rhs_reg = "t6";
      LoadValue(binary.lhs, lhs_reg, os);
      LoadValue(binary.rhs, rhs_reg, os);

      // 3.根据运算符生成对应的RISC-V指令
      switch (binary.op) {
        case KOOPA_RBO_ADD: {
          os << "  add  " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          break;
        }
        case KOOPA_RBO_SUB: {
          os << "  sub " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          break;
        }
        case KOOPA_RBO_MUL: {
          os << "  mul " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          break;
        }
        case KOOPA_RBO_DIV: {
          os << "  div " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          break;
        }
        case KOOPA_RBO_MOD: {
          os << "  rem " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          break;
        }
        case KOOPA_RBO_EQ: {
          os << "  xor " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          os << "  seqz " << res_reg << ", " << res_reg << "\n";
          break;
        }
        case KOOPA_RBO_NOT_EQ: {
          os << "  xor " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          os << "  snez " << res_reg << ", " << res_reg << "\n";
          break;
        }
        case KOOPA_RBO_LT: {
          os << "  slt " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          break;
        }
        case KOOPA_RBO_GT: {
          os << "  slt " << res_reg << ", " << rhs_reg << ", " << lhs_reg << "\n";
          break;
        }
        case KOOPA_RBO_LE: {
          // RISC-V 硬件没有直接的 sle（小于等于）或
          // sge（大于等于）指令，所以编译器用“取反”的办法来实现
          os << "  sgt " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          os << "  seqz " << res_reg << ", " << res_reg << "\n";
          break;
        }
        case KOOPA_RBO_GE: {
          os << "  slt " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          os << "  seqz " << res_reg << ", " << res_reg << "\n";
          break;
        }
        case KOOPA_RBO_AND: {
          os << "  and " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          break;
        }
        case KOOPA_RBO_OR: {
          os << "  or " << res_reg << ", " << lhs_reg << ", " << rhs_reg << "\n";
          break;
        }
        default:
          // 其他二元运算
          assert(false);
      }
      break;
    }
    case KOOPA_RVT_INTEGER: {
      // 整数常量通常被指令引用，不需要单独生成汇编
      break;
    }
    default:
      // 其他类型暂时不考虑
      assert(false);
  }
}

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
  std::unique_ptr<BaseAST> ast;
  auto ret = yyparse(ast);
  // !ret 就是检查 ret == 0，一旦有语法错误（ret != 0）就在这里停下来报错
  assert(!ret);

  // 解析完 AST 后，用 std::stringstream 当“临时水桶”，直接把文本 IR 接进内存里的 std::string
  std::stringstream ss;
  ast->Dump(ss);
  std::string ir_str = ss.str();

  // 当命令行参数指定为 -koopa 模式时，把解析出来的抽象语法树（AST）输出到一个文件里
  if (std::string(mode) == "-koopa") {
    std::ofstream out(output);
    out << ir_str;
  } else if (std::string(mode) == "-riscv") {
    // 1.解析字符串str ，得到Koopa IR程序
    koopa_program_t progrma;  // libkoopa 解析出来的“内部对象”，C/C++ 不能直接遍历
    koopa_error_code_t ret_koopa = koopa_parse_from_string(ir_str.c_str(), &progrma);
    assert(ret_koopa == KOOPA_EC_SUCCESS);  // 确保解析时没有出错

    // 2.创建一个raw progrma builder ，用来构建raw progrma
    koopa_raw_program_builder_t builder = koopa_new_raw_program_builder();

    // 3.将koopa IR程序转换为raw progrma
    koopa_raw_program_t raw =
        koopa_build_raw_program(builder, progrma);  // 方便你遍历的内存数据结构

    // 4.释放Koopa IR程序占用的内存
    koopa_delete_program(progrma);

    // 接下来是遍历raw生成risc-v汇编
    // 打开输出文件，生成RISC-V汇编
    std::ofstream out(output);
    Visit(raw, out);
    out.close();

    // 5.处理完成，释放raw progrma builder占用的内容
    // 注意: raw program 中所有的指针指向的内存均为 raw program builder 的内存
    // 所以不要在 raw program 处理完毕之前释放 builder
    koopa_delete_raw_program_builder(builder);
  }
  return 0;
}

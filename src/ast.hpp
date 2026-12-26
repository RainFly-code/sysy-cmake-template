#pragma once  // 放置头文件被重复包含
#include <iostream>
#include <memory>
#include <ostream>
#include <string>

// 用于生成%0、%1、%2...
inline int now_id = 0;

// AST是什么？AST 需要保留一些必要的语法结构. 或者换句话说, EBNF 长什么样, AST 就可以长什么样. AST
// 保留了程序语法的结构.

// 所有AST的基类
class BaseAST {
  // C++ 的 class 里，成员默认是 private，外部代码无法直接访问，写上 public:
  // 后，下面定义的成员变量就可以在外面直接通过 ast->ident = ... 来读写
 public:
  // 虚析构函数，对象被销毁、内存被释放时自动调用，default告诉编译器“用默认生成的析构函数体就行
  /*virtual，通过一个父类指针去销毁一个子类对象，如果基类的析构函数没有加 virtual，C++ 只会调用
   * BaseAST 的析构函数，加上 virtual 后，销毁时就会顺着继承链把子类里的成员也一并安全释放。*/
  virtual ~BaseAST() = default;
  // 纯虚函数，允许子类根据自己的需要“重写”它的具体行为，const：承诺这个 Dump() 函数只读不写，
  // =0;：表示“基类自己不写实现，强制要求所有继承我的子类都必须自己实现一个 Dump()”
  // 为了既能打印到屏幕、也能直接输出到 hello.koopa 文件 把 Dump() 的参数改成 std::ostream &os
  virtual std::string Dump(std::ostream &os) const = 0;
};

// class 子类 : public
// 父类（公有继承），告诉编译器是BaseAST的一种，请保留它原本公开的接口，并且允许外面把我当成 BaseAST
// 指针来用
class CompUnitAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> func_def;

  // override C++11 提供的安全标签，意思是“我是在重写父类 BaseAST 里的虚函数 Dump()”
  std::string Dump(std::ostream &os) const override {
    func_def->Dump(os);
    return "";
  }
};

// FuncDef
class FuncDefAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> func_type;
  std::string ident;
  std::unique_ptr<BaseAST> block;

  std::string Dump(std::ostream &os) const override {
    os << "fun @" << ident << "(): ";
    func_type->Dump(os);
    os << " {\n";
    block->Dump(os);
    os << "}\n";
    return "";
  }
};

// FuncType
class FuncTypeAST : public BaseAST {
 public:
  std::string type;

  std::string Dump(std::ostream &os) const override {
    if (type == "int") {
      os << "i32";
    }
    return "";
  }
};

// Block
class BlockAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> stmt;

  std::string Dump(std::ostream &os) const override {
    os << "%entry:\n";
    stmt->Dump(os);
    return "";
  }
};

// Stmt ::= "return" Exp ";";
class StmtAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> exp;  // 以前是int number；现在改成指向ExpAST
  std::string Dump(std::ostream &os) const override {
    std::string ret_val = exp->Dump(os);
    os << "  ret " << ret_val << "\n";
    return "";
  }
};

// Exp ::= UnaryExp;
class ExpAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> lor_exp;
  std::string Dump(std::ostream &os) const override { return lor_exp->Dump(os); }
};

// 逻辑或表达式
// LOrExp ::= LAndExp | LOrExp "||" LAndExp
class LOrExpAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> lor_exp;
  std::unique_ptr<BaseAST> land_exp;
  std::string Dump(std::ostream &os) const override {
    if (lor_exp == nullptr) {
      return land_exp->Dump(os);
    } else {
      std::string lhs = lor_exp->Dump(os);
      std::string rhs = land_exp->Dump(os);
      // Koopa IR 只支持按位与或, 而不支持逻辑与或，所以我们采用先做按位或
      // 结果非0，就为1
      std::string tmp = "%" + std::to_string(now_id++);
      os << "  " << tmp << " = or " << lhs << ", " << rhs << "\n";
      std::string res = "%" + std::to_string(now_id++);
      os << " " << res << " = ne " << tmp << ", 0\n";
      return res;
    }
    return "";
  }
};

// 逻辑与表达式
// LAndExp ::= EqExp | LAndExp "&&" EqExp
class LAndExpAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> land_exp;
  std::unique_ptr<BaseAST> eq_exp;
  std::string Dump(std::ostream &os) const override {
    if (land_exp == nullptr) {
      return eq_exp->Dump(os);
    } else {
      std::string lhs = land_exp->Dump(os);
      std::string rhs = eq_exp->Dump(os);
      // 由于IR不支持逻辑与，所以先将lhs和rhs先转成0或1，0为0，非0为1
      std::string lhs_bool = "%" + std::to_string(now_id++);
      os << "  " << lhs_bool << " = ne " << lhs << ", 0\n";
      std::string rhs_bool = "%" + std::to_string(now_id++);
      os << "  " << rhs_bool << " = ne " << rhs << ", 0\n";
      std::string res = "%" + std::to_string(now_id++);
      os << "  " << res << " = and " << lhs_bool << ", " << rhs_bool << "\n";
      return res;
    }
    return "";
  }
};

// 相等性表达式
// EqExp ::= RelExp | EqExp ("==" | "!=") RelExp
class EqExpAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> eq_exp;
  std::string op;  //== , !=
  std::unique_ptr<BaseAST> rel_exp;
  std::string Dump(std::ostream &os) const override {
    if (eq_exp == nullptr) {
      return rel_exp->Dump(os);
    } else {
      std::string lhs = eq_exp->Dump(os);
      std::string rhs = rel_exp->Dump(os);
      std::string res = "%" + std::to_string(now_id++);
      if (op == "==") {
        os << "  " << res << " = eq " << lhs << ", " << rhs << "\n";
      } else if (op == "!=") {
        os << "  " << res << " = ne " << lhs << ", " << rhs << "\n";
      }
      return res;
    }
    return "";
  }
};

// 关系表达式
// RelExp ::= AddExp | RelExp ("<" | ">" | "<=" | ">=") AddExp
class RelExpAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> rel_exp;
  std::unique_ptr<BaseAST> add_exp;
  std::string op;
  std::string Dump(std::ostream &os) const override {
    if (rel_exp == nullptr) {
      return add_exp->Dump(os);
    } else {
      std::string lhs = rel_exp->Dump(os);
      std::string rhs = add_exp->Dump(os);
      std::string res = "%" + std::to_string(now_id++);
      if (op == "<") {
        os << "  " << res << " = lt " << lhs << ", " << rhs << "\n";
      } else if (op == ">") {
        os << "  " << res << " = gt " << lhs << ", " << rhs << "\n";
      } else if (op == "<=") {
        os << "  " << res << " = le " << lhs << ", " << rhs << "\n";
      } else if (op == ">=") {
        os << "  " << res << " = ge " << lhs << ", " << rhs << "\n";
      }
      return res;
    }
    return "";
  }
};

// AddExp ::= MulExp | AddExp ("+" | "-") MulExp;
class AddExpAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> add_exp;  // 当时二元运算式非空
  char op = '\0';
  std::unique_ptr<BaseAST> mul_exp;
  std::string Dump(std::ostream &os) const override {
    if ((add_exp == nullptr)) {  // 等价于MulExp
      return mul_exp->Dump(os);
    } else {  // 对应于二元运算
      std::string lhs = add_exp->Dump(os);
      std::string rhs = mul_exp->Dump(os);
      std::string res = "%" + std::to_string(now_id++);  // 计算的结果存放的位置
      if (op == '+') {
        os << "  " << res << " = add " << lhs << ", " << rhs << "\n";
      } else if (op == '-') {
        os << "  " << res << " = sub " << lhs << ", " << rhs << "\n";
      }
      return res;
    }
    return "";
  }
};

// 乘除模表达式
// MulExp ::= UnaryExp | MulExp ("*" | "/" | "%") UnaryExp;
class MulExpAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> mul_exp;  // 二元运算式非空
  char op = '\0';
  std::unique_ptr<BaseAST> unary_exp;
  std::string Dump(std::ostream &os) const override {
    if (mul_exp == nullptr) {
      return unary_exp->Dump(os);
    } else {
      std::string lhs = mul_exp->Dump(os);
      std::string rhs = unary_exp->Dump(os);
      std::string res = "%" + std::to_string(now_id++);
      if (op == '*') {
        os << "  " << res << " = mul " << lhs << ", " << rhs << "\n";
      } else if (op == '/') {
        os << "  " << res << " = div " << lhs << ", " << rhs << "\n";
      } else if (op == '%') {
        os << "  " << res << " = mod " << lhs << ", " << rhs << "\n";
      }
      return res;
    }
    return "";
  }
};

// PrimaryExp ::= "(" Exp ")" | Number;
class PrimaryExpAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> exp;  // 分支1: 括号表达式
  int number;                    // 分支2: 数字
  std::string Dump(std::ostream &os) const override {
    if (exp != nullptr) {
      return exp->Dump(os);
    } else {
      return std::to_string(number);
    }
  }
};

// UnaryExp ::= PrimaryExp | UnaryOp UnaryExp;
class UnaryExpAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> primary_exp;  // 分支1: PrimaryExp
  char unary_op;                         // 分支2: '+', '-', '!'
  std::unique_ptr<BaseAST> unary_exp;    // 分支2: UnaryExp
  std::string Dump(std::ostream &os) const override {
    if (primary_exp != nullptr) {
      return primary_exp->Dump(os);
    } else {
      std::string operand = unary_exp->Dump(os);
      if (unary_op == '+') {
        return operand;
      } else if (unary_op == '-') {
        std::string res = "%" + std::to_string(now_id++);
        os << "  " << res << " = sub 0, " << operand << "\n";
        return res;
      } else if (unary_op == '!') {
        std::string res = "%" + std::to_string(now_id++);
        os << "  " << res << " = eq " << operand << ", 0\n";
        return res;
      }
    }
    return "";
  }
};

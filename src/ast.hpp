#pragma once  // 放置头文件被重复包含
#include <memory>
#include <string>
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
};

// class 子类 : public
// 父类（公有继承），告诉编译器是BaseAST的一种，请保留它原本公开的接口，并且允许外面把我当成 BaseAST
// 指针来用
class CompUnitAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> func_def;
};

// FuncDef
class FuncDefAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> func_type;
  std::string ident;
  std::unique_ptr<BaseAST> block;
};

// FuncType
class FuncTypeAST : public BaseAST {
 public:
  std::string type;
};

// Block
class BlockAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> stmt;
};

// Stmt
class StmtAST : public BaseAST {
 public:
  int number;
};
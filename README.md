# Aegleseeker-Compiler

![Songs_aegleseeker](./pictures/Aegleseeker.jpg)

---

## 项目描述

Aegleseeker-Compiler（[GitHub - Aegleseeker-Compile-Lesson-Experiment/Compiler · GitHub](https://github.com/Aegleseeker-Compile-Lesson-Experiment/Compiler/tree/main)） 是基于武汉大学课程《编译系统实践》实现的基于 $\mathcal{RISC-V}$ 汇编语言的编译器。编译器以课程文档 [课程总览 | 编译原理实验](https://lightsmilew.github.io/compiler-principles/docs/labs/capstone) 为参考，，不依赖外部分析生成工具，从头至尾基于文档、自己思考和 AI 辅助完成。编译器数千行代码均为原创实现，涵盖**词法分析**、**语法分析**、**语义分析**、**中间代码生成**、**中间代码优化**、**目标代码生成**和**目标代码优化**等编译系统核心功能：

- **词法分析**：

  极简实现。

- **语法分析**：

  通过 `MatchedStmt`/`OpenStmt` 划分消除悬空 `else` 二义性，并在文法层完整刻画表达式优先级。

  实现可空集不动点求解、基于 Tarjan 强连通分量缩点与 DAG 拓扑传播的 `FIRST`/`FOLLOW` 集计算，以及左递归消除模块。

  实现 `LL(1)`，`SLR(1)`，`LR(1)` 和 `LALR(1)` 共四种语法分析方法，最终使用 `LALR(1)`。

- **语义分析**：

  在 `LALR(1)` 移进/归约过程中自底向上构建结构化 `AST`。

  维护链式块级作用域符号表，支持变量遮蔽、编译期常量求值与追踪。

  支持全量语义错误检查并输出精确行号。

- **中间代码生成**：

  生成符合规范的文本 LLVM IR，保存至 `output.ll`，使用 `ptr` 不透明指针及 `alloca`/`load`/`store`/`icmp`/`br i1`/`zext` 和供后端与优化器使用的内部结构化三地址 IR。

  后续由于优化需求剔除其中 $i_{32}\to i_{1}$ 转化，但保留整体框架，支持 `&&`、`||` 短路求值，并完成控制流图构建与不可达基本块裁剪。

  实现完整的 `mem2reg`，包括基于逆后序与 Cooper 迭代支配算法计算支配者与支配边界，结合活跃性分析进行剪枝 `PHI` 插入，再经支配树 DFS 完成变量重命名与别名消解；在生成汇编前执行关键边拆分和带临时变量的并行拷贝 `PHI` 消除。

- **中间代码优化**：

  - **尾递归消除**：识别自身尾调用紧接返回的模式，改写为参数更新与回到函数头标签的循环跳转。
  - **常量传播与折叠**：折叠整数算术与比较指令，将常量条件分支退化为无条件跳转并裁剪不可达块。
  - **死分支与死代码消除**：迭代删除无用 `ALLOCA`、死 `STORE` 及零引用纯指令。
  - **无副作用有界空循环消除**：识别无调用、无嵌套分支且循环计数具备非零常量步进的简单 `while` 循环，若循环内写入槽在循环外未被读取则直接跳转跳过。
  - **过程间叶函数内联**：迭代内联无循环叶函数，并将被内联函数的 `ALLOCA` 上提到调用者入口块。
  - **支配树公共子表达式消除**：沿支配树消除重复的 `ADD`/`SUB`/`MUL`/`SDIV`/`SREM`，在循环优化前后各执行一次。
  - **线性表达式化简与重排**：在基本块内展平单次使用的 `ADD`/`SUB`/`MOV`/常数 `MUL` 表达式树，合并同类项与常数，并按支配深度、正负号与归纳变量优先级重排，减少指令数并暴露循环不变量。
  - **循环不变量外提与加法重结合**：基于支配回边识别自然循环，自动创建 preheader 块并更新 `PHI`；通过多轮 `LICM → 加法重结合 → LICM → IVSR → LICM → CSE` 流水线将 `(var + inv1) + inv2` 重组为 `var + (inv1 + inv2)` 并外提不变量。
  - **归纳变量强度削弱**：识别单前驱/单回边自然循环中的基本归纳变量，将派生表达式改写为步长递增的辅助归纳变量。
  - **过程间整数值域与非负性分析**：在调用图与 CFG 上执行带 widening 的 32 位有符号区间不动点分析，结合支配边上的分支条件收敛，识别可证明非负的虚拟寄存器，为目标代码生成提供无符号移位/掩码优化依据。

- **目标代码生成**：

  基于活跃区间与线性扫描寄存器分配执行数据流活跃性分析并构建带跨调用标记的活跃区间，区分调用者保存池与被调用者保存池，实现更好地物理寄存器分配方案。

  遵循 `RV64GC / lp64d` 调用约定与 32 位 `int` 语义构建函数调用约定。

  生成结构化 `AsmInst` 序列后统一序列化输出，输出部分内置 `_start` 入口，与 `third_party/toyc/libtoyc.a` 链接运行。

- **目标代码优化**：

  一些肉眼可见的简单优化，比如将单次使用的 `icmp_*` + `br_cond` 直接融合为零比较分支。

  **常数乘除模强度削弱**：    

  - 常数乘法：特判 `0`/`1`/`-1`，并用迭代加深 DFS合成 `slliw`/`addw`/`subw` 移位加减序列，无解时回退至 `mulw`。
- 常数除法与取模：结合过程间非负性分析，对不同被除数执行不同优化。
  
**汇编级窥孔优化**。

---

队伍名：


$$
𝓐𝓮𝓰𝓵𝓮𝓼𝓮𝓮𝓴𝓮𝓻
$$


队员：

- **黄羽翔**（2024302061069@whu.edu.cn）
- **徐昊源**（）：
- **陈志业**（2815142682@qq.com）
- **孙旺宏**（2291760414@qq.com）：

## 完成情况

线上评测：

- **词法分析**：$`100`$ 分。
- **语法分析及语义分析**：$`100`$ 分。
- **代码生成及优化**：$`85+15=100`$ 分。

总计


$$
\frac{100+100+100}{3}=100
$$


## 项目结构

`main` 分支：

```
Compiler/
├── docs/                                  # 文档
├── docs_source/                           # 素材
├── pictures/                              # 图片
├── src/                                   # 编译器源码
│   ├── Analyser/                          # 语法分析
│   │   ├── analyser.cpp / analyser.h      # 语法分析主模块
│   │   ├── init.cpp / init.h              # 初始化
│   │   ├── lalr1.cpp / lalr1.h
│   │   ├── ll1.cpp / ll1.h
│   │   ├── lr1.cpp / lr1.h
│   │   ├── slr1.cpp / slr1.h
│   │   └── tools.cpp / tools.h            # 工具函数
│   ├── Optimizer/                         # 优化
│   │   └── optimizer.cpp / optimizer.h    # 覆盖 IR 优化和汇编优化
│   ├── Sementiser/                        # LLVMIR & 代码生成 & 语义分析
│   │   ├── codegen.cpp / codegen.h        # RISC-V 代码生成与小部分优化
│   │   ├── irgen.cpp / irgen.h            # LLVMIR 生成与小部分优化
│   │   └── sementiser.cpp / sementiser.h  # 主模块, 覆盖语义分析
│   ├── Tokenizer/                         # 词法分析
│   │   └── tokenizer.cpp / tokenizer.h
│   └── main.cpp                           # 程序主入口
├── third_party/                           # 第三方组件 & 自有组件
│   ├── dots/                              # 语法分析图
│   ├── toyc/                              # 语法分析图
│   │   └── libtoyc.a                      # 第三方函数
│   └── larry                              # 文法
├── LICENSE
├── Makefile
└── README.md                              # 本文件
```

`xhy` 分支：



`czy` 分支：

```
Compiler/
├── analyser/                              # 词法分析器（独立 CMake 工程）
│   ├── CMakeLists.txt
│   └── src/
│       ├── lexer.cpp / lexer.h            # 词法分析
│       ├── main.cpp                       # 程序主入口
│       ├── token.cpp / token.h            # Token 定义
│       └── token_stream.h                 # Token 流
├── third_party/                           # 第三方组件 & 自有组件
│   └── toyc/
│       └── libtoyc.a                      # 第三方函数
├── LICENSE
├── Makefile
└── README.md                              # 本文件
```

## 运行说明

以下操作基于 `Ubuntu 26.04 LTS`，可以完全展示本项目的功能。

---

**环境构建**

```shell
sudo apt update
sudo apt install -y ca-certificates curl git build-essential cmake unzip xz-utils file python3 qemu-user qemu-system-misc qemu-utils gdb-multiarch gcc-riscv64-unknown-elf u-boot-qemu
```

```shell
git config --global user.name "Your name"
git config --global user.email "Your email"
```

---

**项目部署**

获取本项目，这里选择 `main` 分支：

```shell
git clone https://github.com/Aegleseeker-Compile-Lesson-Experiment/Compiler.git
```

在项目根目录执行全量编译：

```shell
make
```

---

**基本功能**

假设 `test.c` 是待编译源文件，`test` 是可执行文件，`test.in` 是可执行文件的输入，`test.out` 是可执行文件的输出，`test.s` 是生成的汇编，`output.ll` 是生成的 `LLVMIR`。

```shell
./compiler -token < test.c                   # 词法分析
./compiler -ast < test.c                     # 语法 & 语义分析, 并生成 LLAR(1) 文法图文本文件
./compiler -asm < test.c > test.s            # 生成 RISC-V 汇编
./compiler -asm -opt < test.c > test.s       # 施加优化生成 RISC-V 汇编
riscv64-unknown-elf-gcc -march=rv64gc \
-mabi=lp64d \
-nostdlib \
-static test.s \
third_party/toyc/libtoyc.a -o test           # 生成 test
qemu-riscv64 ./test < test.in > test.out     # 运行可执行文件
```

---

**额外功能**

下面的指令可以生成 LALR(1) 分析法对 toyC 分析生成的语法分析图。

```shell
sudo apt install graphviz
dot -Tsvg ./third_party/dots/lalr_dfa.dot -o ./lalr_dfa.svg
```
# myc 编译器

`myc` 是一个手写的小型编译器，面向自研的 `myc` 语言。
它将 `.myc` 源文件经过词法、语法、语义分析，生成 LLVM IR，
再通过 LLVM 的 TargetMachine 直接输出 Windows COFF 目标文件（`.obj`）。
代码生成阶段不依赖外部 Clang。

## 当前状态

项目处于早期阶段。目前支持：

- 顶层函数声明：`fn 名字(参数: 类型, ...) -> 返回类型 { ... }`
- 类型：`int`（i32）、`float`（double）、`bool`（i1）、`void`
- 语句：`let`、`return`、`if / else`、表达式语句、块
- 表达式：算术、比较、逻辑运算、函数调用
- 混合算术中的 int 到 float 隐式提升

尚未支持：`while` 循环（IR 生成待补全）、赋值语句、字符串、数组、
结构体、全局变量、标准库、`extern` 声明。

## 构建

环境要求：

- Windows 10/11 x64
- Visual Studio 2022 或更新版本，带 C++ 桌面开发工作负载
- CMake 3.20 及以上
- LLVM 开发库（从源码构建或完整 SDK）

配置与构建：

    cmake -S . -B build -DLLVM_DIR=<llvm路径>/lib/cmake/llvm
    cmake --build build --config Release

可执行文件位于 `build/bin/myc.exe`（Debug 构建为
`build/bin/Debug/myc.exe`）。

## 用法

    myc <输入.myc> [-o <输出.obj>] [--emit-llvm]

示例：

    myc examples/hello.myc
    myc examples/hello.myc -o out/hello.obj
    myc examples/hello.myc --emit-llvm

`--emit-llvm` 会额外把生成的 LLVM IR 打印到标准输出，便于检查。

生成的目标文件需要交给系统链接器才能变成可执行文件，例如：

    clang examples/hello.obj -o hello.exe
    link examples/hello.obj /OUT:hello.exe /SUBSYSTEM:CONSOLE

运行 `hello.exe`，`main` 的返回值即进程退出码。

## 项目结构

    myc/
      CMakeLists.txt
      src/
        support/        源文件管理与诊断
        frontend/
          lexer/        词法分析
          parser/       递归下降 + Pratt 语法分析，AST
          sema/         符号表、类型检查
        middle/
          codegen_ir/   AST 到 LLVM IR
        backend/
          llvm_backend/ 通过 LLVM TargetMachine 输出 COFF 目标文件
        main.cpp        驱动
      examples/         .myc 示例程序

## 语言示例

    // 注释使用 // 和 /* ... */
    fn main() -> int {
        let x = 42;
        let y = 3.14;
        if (x >= 10 && x != 0) {
            return x + 1 * 2 - 3 / 4 % 5;
        } else {
            return 0;
        }
    }

## 已知限制

- 语义检查目前会对 `if/else` 两个分支都 return 的函数误报“可能未在所有路径返回值”，
  后续会用真正的控制流分析替换。
- 字符串字面量目前会被语义分析拒绝。
- 仅支持 X86 64 位 Windows 目标。

## 许可证

本项目自身源码采用 MIT 许可证，见 `LICENSE`。

GitHub Releases 中的预编译二进制静态链接了 LLVM 库。
LLVM 采用 Apache License v2.0 with LLVM Exceptions 分发，
完整许可证文本见 `LICENSE-LLVM.txt`。
LLVM 版权归其各自贡献者所有，详见 https://llvm.org/ 。
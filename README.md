# MyCompiler

`MyCompiler` 是一个手写的小型编译器，面向自研的 `myc` 语言。
它把 `.myc` 源文件经过词法、语法、语义分析，生成 LLVM IR，
再通过 LLVM 的 TargetMachine 输出 Windows COFF 目标文件（`.obj`），
并用内嵌的 LLD COFF 链接器直接链接成 `.exe`。

代码生成和链接阶段都不依赖外部 Clang、link.exe 或 Visual Studio 命令行环境。

## 当前状态

项目处于早期版本，语言能力已足够写真实的小程序。目前支持：

- 顶层函数声明：`fn 名字(参数: 类型, ...) -> 返回类型 { ... }`
- `extern fn` 声明，可调用 `printf` 等 C 库函数
- 类型：`int`（i32）、`float`（double）、`bool`（i1）、`string`（i8*）、`void`
- 语句：`let`、赋值 `x = expr;`、`return`、`if / else`、`while`、表达式语句、块
- 表达式：算术、比较、逻辑运算、函数调用、字符串字面量
- 混合算术中 int 到 float 的隐式提升

尚未支持：`for`、`break`、`continue`、数组、结构体、指针、全局变量、模块、
变参函数声明（`...`）、标准库。

## 构建

环境要求：

- Windows 10/11 x64
- Visual Studio 2022 或更新版本，带 C++ 桌面开发工作负载
- CMake 3.20 及以上
- LLVM 24 开发库（需包含 LLD；建议从源码构建）

配置与构建：

    cmake -S . -B build -DLLVM_DIR=<llvm路径>/lib/cmake/llvm
    cmake --build build --config Release

可执行文件位于 `build/bin/myc_ir_demo.exe`。

## 用法

    myc_ir_demo.exe <输入.myc> [-o <输出.obj>] [--emit-llvm] [--link]

选项：

- `-o <路径>`：指定输出的目标文件路径（默认与输入同名 `.obj`）
- `--emit-llvm`：额外把生成的 LLVM IR 打印到标准输出
- `--link`：使用内嵌 LLD COFF 链接器，将 `.obj` 链接为 `.exe`
- `-h, --help`：显示帮助

示例：

    myc_ir_demo.exe examples/hello.myc
    myc_ir_demo.exe examples/hello.myc -o out/hello.obj
    myc_ir_demo.exe examples/hello.myc --emit-llvm
    myc_ir_demo.exe examples/print_sum.myc --link

`--link` 会在 `.obj` 同目录生成同名 `.exe`。

## 链接阶段说明

`--link` 使用内嵌的 LLD COFF 链接器，不调用外部 `clang.exe` 或 `link.exe`。
链接需要系统提供 C 运行时库：`msvcrt.lib` 和 `legacy_stdio_definitions.lib`
（后者用于解析 `printf` 等旧式 stdio 符号）。这两者来自 Windows SDK / Visual Studio。
在普通 PowerShell 中已验证可用：LLD 会自动探测本机的 Visual Studio 与 Windows SDK 路径。

如果目标机器上没有安装 Windows SDK，链接会报找不到对应的 `.lib`。此时需要安装
Windows SDK，或手动提供库路径。

## 项目结构

    myc/
      CMakeLists.txt
      src/
        support/            源文件管理与诊断
        frontend/
          lexer/            词法分析
          parser/           递归下降 + Pratt 语法分析，AST
          sema/             符号表、类型检查
        middle/
          codegen_ir/       AST 到 LLVM IR
        backend/
          llvm_backend/     目标文件生成（TargetMachine）与内嵌 LLD 链接
        main.cpp            驱动
      examples/             .myc 示例程序
      tests/
        integration/
          run_tests.py      集成测试驱动
          cases/            .myc 用例与期望文件

## 语言示例

    extern fn printf(format: string, x: int) -> int;

    fn main() -> int {
        let sum = 0;
        let i = 1;
        while (i <= 100) {
            sum = sum + i;
            i = i + 1;
        }
        printf("sum = %d\n", sum);
        return 0;
    }

其他示例见 `examples/` 目录。

## 集成测试

    python tests/integration/run_tests.py --myc build/bin/myc_ir_demo.exe

测试用例在 `tests/integration/cases/` 下，约定：

- `<case>.exit.expect`：检查程序退出码
- `<case>.stdout.expect`：检查程序标准输出
- 文件名以 `err_` 开头：只检查编译失败，不运行

当前 9 个用例全部通过。

## 已知限制

- 仅支持 X86 64 位 Windows 目标。
- 不支持 `break` / `continue` / `for`。
- `printf` 需要固定参数个数的 extern 声明；变参 `...` 尚未支持。
- 不支持数组、结构体、指针、全局变量、模块、标准库。
- `--link` 依赖系统存在 Windows SDK 提供的 CRT 库。

## 许可证

本项目自身源码采用 MIT 许可证，见 `LICENSE`。

GitHub Releases 中的预编译二进制静态链接了 LLVM 与 LLD。
LLVM 与 LLD 采用 Apache License v2.0 with LLVM Exceptions 分发，
完整许可证文本见 `LICENSE-LLVM.txt`。
LLVM 版权归其各自贡献者所有，详见 https://llvm.org/ 。
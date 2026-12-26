#!/usr/bin/env python3
"""
MyCompiler 集成测试驱动。
用法: python run_tests.py [--myc path/to/myc.exe] [--cases cases_dir]
对每个 .myc 文件：
  - 以 --link 编译；若文件名以 err_ 开头，期望编译失败（非 0 退出码）
  - 否则运行生成的 .exe，比对退出码；若存在 <case>.stdout.expect，比对 stdout
"""
import argparse
import pathlib
import subprocess
import sys

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--myc", default="build/bin/myc_ir_demo.exe",
                    help="path to the compiler executable")
    ap.add_argument("--cases", default="tests/integration/cases",
                    help="directory with .myc test cases")
    args = ap.parse_args()

    myc = pathlib.Path(args.myc).resolve()
    if not myc.exists():
        print(f"compiler not found: {myc}", file=sys.stderr)
        return 2

    cases_dir = pathlib.Path(args.cases).resolve()
    cases = sorted(cases_dir.glob("*.myc"))
    if not cases:
        print(f"no .myc cases in {cases_dir}", file=sys.stderr)
        return 2

    passed = failed = 0
    for case in cases:
        name = case.stem
        expect_err = name.startswith("err_")
        obj = case.with_suffix(".obj")
        exe = case.with_suffix(".exe")

        # 清理旧产物
        for p in (obj, exe):
            if p.exists():
                p.unlink()

        # 编译+链接
        comp = subprocess.run(
            [str(myc), str(case), "--link"],
            capture_output=True, text=True)
        if expect_err:
            if comp.returncode != 0:
                print(f"PASS  {name}  (expected compile failure)")
                passed += 1
            else:
                print(f"FAIL  {name}  (expected compile failure, got success)")
                failed += 1
            continue

        if comp.returncode != 0:
            print(f"FAIL  {name}  (compile/link failed)")
            print(comp.stderr)
            failed += 1
            continue

        # 运行
        run = subprocess.run([str(exe)], capture_output=True, text=True)

        # 退出码期望：从 <case>.exit.expect 读取，否则忽略
        exit_expect_path = case.with_suffix(".exit.expect")
        if exit_expect_path.exists():
            want_rc = int(exit_expect_path.read_text().strip())
            if run.returncode != want_rc:
                print(f"FAIL  {name}  (exit code {run.returncode}, want {want_rc})")
                failed += 1
                continue

        # stdout 期望
        stdout_expect_path = case.with_suffix(".stdout.expect")
        if stdout_expect_path.exists():
            want = stdout_expect_path.read_text()
            if run.stdout != want:
                print(f"FAIL  {name}  (stdout mismatch)")
                print(f"  want: {want!r}")
                print(f"  got:  {run.stdout!r}")
                failed += 1
                continue

        print(f"PASS  {name}")
        passed += 1

    print(f"\n{passed} passed, {failed} failed")
    return 0 if failed == 0 else 1

if __name__ == "__main__":
    sys.exit(main())
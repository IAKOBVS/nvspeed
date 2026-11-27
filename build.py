#!/usr/bin/env python3

import os
import re
import shlex
import shutil
import subprocess
import sys
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
from typing import Final, Sequence, cast

USAGE: Final[str] = "usage: python3 build.py {build|test|all|clean|distclean|config|install|uninstall|spec-check|help}"
TEST_BINARIES: Final[tuple[str, ...]] = ("test", "test_print", "test_notemp")
TEST_TARGETS: Final[tuple[tuple[str, str, tuple[str, ...]], ...]] = (
    ("test", "tests/tests.c", ()),
    ("test_print", "tests/test_print.c", ("-Wno-analyzer-fd-leak",)),
    ("test_notemp", "tests/test_notemp.c", ("-Wno-unused-function", "-Wno-unused-variable")),
)
BASE_CFLAGS: Final[tuple[str, ...]] = (
    "-L/opt/cuda/lib64",
    "-lnvidia-ml",
    "-g",
    "-O2",
    "-flto",
    "-march=native",
    "-fanalyzer",
    "-Wno-unknown-argument",
    "-Wpedantic",
    "-pedantic",
    "-Wall",
    "-Wextra",
    "-Wuninitialized",
    "-Wshadow",
    "-Warray-bounds",
    "-Wnull-dereference",
    "-Wformat",
    "-Wunused",
    "-Wwrite-strings",
)
SPEC_FILES: Final[tuple[str, ...]] = ("nvspeed.c", "nvspeed-print.c", "macros.h", "config.def.h")
SPEC_TAGS: Final[tuple[str, ...]] = (
    "@brief",
    "@pre",
    "@post",
    "@return",
    "@par Side Effects:",
    "@par Threading and Reentrancy:",
    "@note",
    "@anchor",
)
ANCHOR_PATTERN: Final[re.Pattern[str]] = re.compile(r"@anchor\s+(spec_[A-Za-z0-9_]+)")
DOCBLOCK_PATTERN: Final[re.Pattern[str]] = re.compile(r"/\*\*(.*?)\*/", re.S)
TEST_DEF_PATTERN: Final[re.Pattern[str]] = re.compile(
    r"(?m)^(test_spec_[A-Za-z0-9_]+)\s*\(\s*void\s*\)\s*\{"
)
TEST_RUN_PATTERN: Final[re.Pattern[str]] = re.compile(r"T_RUN\((test_spec_[A-Za-z0-9_]+)\)")
HELP_COMMANDS: Final[frozenset[str]] = frozenset({"-h", "--help", "help"})
NINJA_COMMANDS: Final[frozenset[str]] = frozenset(
    {"build", "test", "all", "clean", "distclean", "install"}
)


@dataclass(frozen=True)
class Arguments:
    command: str


@dataclass(frozen=True)
class CommandResult:
    returncode: int
    stdout: str
    stderr: str


def ninja_escape(value: str) -> str:
    if "\n" in value or "\r" in value:
        raise ValueError("newlines are not supported in build flags")
    return value.replace("$", "$$")


def ninja_value(tokens: Sequence[str]) -> str:
    return " ".join(ninja_escape(shlex.quote(token)) for token in tokens)


def env_tokens(name: str) -> list[str]:
    return shlex.split(os.environ.get(name, ""))


def compiler_tokens() -> list[str]:
    tokens = shlex.split(os.environ.get("CC", "cc"))
    if not tokens:
        raise ValueError("CC is empty")
    return tokens


def build_flags() -> tuple[list[str], list[str], list[str]]:
    cflags = env_tokens("CFLAGS")
    cflags.extend(BASE_CFLAGS)
    return cflags, env_tokens("CPPFLAGS"), env_tokens("LDFLAGS")


def ensure_config(root: Path) -> None:
    config = root / "config.h"
    if config.exists():
        return
    source = root / "config.def.h"
    if not source.is_file():
        raise FileNotFoundError(f"missing {source}")
    shutil.copyfile(source, config)


def write_ninja(
    root: Path,
    compiler: Sequence[str],
    cflags: Sequence[str],
    cppflags: Sequence[str],
    ldflags: Sequence[str],
) -> None:
    lines = [
        "ninja_required_version = 1.11",
        f"cc = {ninja_value(compiler)}",
        f"cflags = {ninja_value(cflags)}",
        f"cppflags = {ninja_value(cppflags)}",
        f"ldflags = {ninja_value(ldflags)}",
        "",
        "rule cc",
        "  command = $cc -o $out $src $cflags $cppflags $ldflags",
        "  description = CC $out",
        "",
        "rule cctest",
        "  command = $cc -I. -o $out $src $cflags $cppflags $ldflags",
        "  description = CC $out",
        "",
        "rule clean",
        "  command = rm -f $files",
        "  description = CLEAN $out",
        "",
        "build nvspeed: cc nvspeed.c | config.h macros.h",
        "  src = nvspeed.c",
        "build nvspeed-print: cc nvspeed-print.c | config.h macros.h nvspeed",
        "  src = nvspeed-print.c",
    ]
    for name, source, extra in TEST_TARGETS:
        lines.extend(
            [
                f"build {name}: cctest {source} | config.h macros.h tests/test.h tests/fake_nvml.h",
                f"  src = {source}",
                f"  cflags = {ninja_value(list(cflags) + list(extra))}",
            ]
        )
    clean_files = " ".join(("nvspeed", "nvspeed-print") + TEST_BINARIES)
    lines.extend(
        [
            "",
            "build build: phony nvspeed nvspeed-print",
            "build test-binaries: phony test test_print test_notemp",
            "build all: phony nvspeed nvspeed-print test test_print test_notemp",
            "",
            "build clean: clean",
            f"  files = {clean_files}",
            "build distclean: clean",
            f"  files = {clean_files} build.ninja .ninja_deps .ninja_log",
        ]
    )
    content = "\n".join(lines) + "\n"
    path = root / "build.ninja"
    if not path.exists() or path.read_text(encoding="utf-8") != content:
        path.write_text(content, encoding="utf-8")


def run_status(argv: Sequence[str], root: Path) -> int:
    completed = subprocess.run(argv, cwd=root, check=False)
    return completed.returncode


def run_captured(argv: Sequence[str], root: Path) -> CommandResult:
    completed = subprocess.run(
        argv, cwd=root, check=False, capture_output=True, text=True
    )
    return CommandResult(
        returncode=completed.returncode,
        stdout=completed.stdout,
        stderr=completed.stderr,
    )


def run_ninja(root: Path, ninja: str, target: str) -> int:
    return run_status([ninja, "-f", "build.ninja", target], root)


def run_binary(root: Path, name: str) -> tuple[int, int, int]:
    result = run_captured([str(root / name)], root)
    sys.stdout.write(result.stdout)
    sys.stderr.write(result.stderr)
    sys.stdout.flush()
    sys.stderr.flush()
    result_lines = result.stdout.splitlines()
    ok_lines = sum(line.startswith("ok: ") for line in result_lines)
    pass_lines = sum("PASS" in line for line in result_lines)
    return result.returncode, ok_lines, pass_lines


def run_tests(root: Path) -> int:
    total_ok = 0
    total_pass = 0
    for name in TEST_BINARIES:
        print(f"=== {name} ===", flush=True)
        code, ok_lines, pass_lines = run_binary(root, name)
        total_ok += ok_lines
        total_pass += pass_lines
        if code != 0:
            print(f"build.py: {name} failed with exit code {code}", file=sys.stderr)
            return code
    print(
        f"test summary: {len(TEST_BINARIES)} binaries, {total_ok} ok lines, "
        f"{total_pass} PASS lines",
        flush=True,
    )
    return 0


def spec_check(root: Path) -> int:
    problems: list[str] = []
    anchors: list[str] = []
    for name in SPEC_FILES:
        path = root / name
        text = path.read_text(encoding="utf-8")
        for block_match in DOCBLOCK_PATTERN.finditer(text):
            block = cast(str, block_match.group(1))
            anchor_match = ANCHOR_PATTERN.search(block)
            if anchor_match is None:
                continue
            anchor = cast(str, anchor_match.group(1))
            anchors.append(anchor)
            missing = [tag for tag in SPEC_TAGS if tag not in block]
            if missing:
                problems.append(f"{name}: {anchor}: missing {', '.join(missing)}")
    duplicates = sorted(
        anchor for anchor, count in Counter(anchors).items() if count > 1
    )
    if duplicates:
        problems.append("duplicate anchors: " + ", ".join(duplicates))
    test_defs: set[str] = set()
    test_runs: set[str] = set()
    for path in sorted((root / "tests").glob("*.c")):
        text = path.read_text(encoding="utf-8")
        test_defs.update(
            cast(str, match.group(1)) for match in TEST_DEF_PATTERN.finditer(text)
        )
        test_runs.update(
            cast(str, match.group(1)) for match in TEST_RUN_PATTERN.finditer(text)
        )
    missing_runs = sorted(test_defs - test_runs)
    missing_defs = sorted(test_runs - test_defs)
    if missing_runs:
        problems.append("tests without T_RUN: " + ", ".join(missing_runs))
    if missing_defs:
        problems.append("T_RUN calls without tests: " + ", ".join(missing_defs))
    if problems:
        for problem in problems:
            print(problem, file=sys.stderr)
        return 1
    print(
        f"spec-check: {len(anchors)} anchors, {len(test_defs)} test functions, "
        f"{len(test_runs)} T_RUN calls: PASS"
    )
    return 0


def install_dir() -> Path:
    return Path(os.environ.get("DESTDIR", "") + os.environ.get("PREFIX", "/usr/local")) / "bin"


def install(root: Path, ninja: str) -> int:
    code = run_ninja(root, ninja, "build")
    if code != 0:
        return code
    target = install_dir()
    target.mkdir(parents=True, exist_ok=True)
    binaries = [root / "nvspeed", root / "nvspeed-print"]
    for binary in binaries:
        os.chmod(binary, 0o755)
    rsync = shutil.which("rsync")
    if rsync is not None:
        argv = [rsync, "-a", "-r", "-c"]
        argv.extend(str(binary) for binary in binaries)
        argv.append(str(target))
        return run_status(argv, root)
    for binary in binaries:
        shutil.copy2(binary, target / binary.name)
    return 0


def uninstall() -> int:
    target = install_dir()
    for name in ("nvspeed", "nvspeed-print"):
        (target / name).unlink(missing_ok=True)
    return 0


def parse_args(argv: Sequence[str]) -> Arguments | None:
    args = list(argv[1:])
    if len(args) == 1 and args[0] in HELP_COMMANDS:
        return Arguments("help")
    if not args:
        return Arguments("build")
    if len(args) != 1:
        return None
    return Arguments(args[0])


def main(argv: Sequence[str]) -> int:
    root = Path(__file__).resolve().parent
    arguments = parse_args(argv)
    if arguments is None:
        print(USAGE, file=sys.stderr)
        return 2
    command = arguments.command
    if command == "help":
        print(USAGE)
        return 0
    try:
        if command == "spec-check":
            return spec_check(root)
        if command == "config":
            ensure_config(root)
            return 0
        if command == "uninstall":
            return uninstall()
        if command not in NINJA_COMMANDS:
            print(f"build.py: unknown command: {command}", file=sys.stderr)
            print(USAGE, file=sys.stderr)
            return 2
        ninja = shutil.which("ninja")
        if ninja is None:
            print("build.py: ninja not found in PATH", file=sys.stderr)
            return 1
        if command not in {"clean", "distclean"}:
            ensure_config(root)
        cflags, cppflags, ldflags = build_flags()
        write_ninja(root, compiler_tokens(), cflags, cppflags, ldflags)
        if command == "build":
            return run_ninja(root, ninja, "build")
        if command == "test":
            code = run_ninja(root, ninja, "test-binaries")
            if code != 0:
                return code
            return run_tests(root)
        if command == "all":
            return run_ninja(root, ninja, "all")
        if command == "clean":
            return run_ninja(root, ninja, "clean")
        if command == "distclean":
            code = run_ninja(root, ninja, "distclean")
            if code != 0:
                return code
            (root / ".ninja_log").unlink(missing_ok=True)
            (root / ".ninja_deps").unlink(missing_ok=True)
            return 0
        return install(root, ninja)
    except (OSError, ValueError) as exc:
        print(f"build.py: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))

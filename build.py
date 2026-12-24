#!/usr/bin/env python3

import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
from typing import Final, Sequence, cast

USAGE: Final[str] = "usage: python3 build.py {build|test|test-legacy-nvml|all|clean|distclean|config|install|uninstall|spec-check|coverage|safety|asan-ubsan|help}"
TEST_TMP_DIRS: Final[tuple[str, ...]] = ("nvspeed-it", "nvspeed-print-it", "nvspeed-notemp")
TEST_TMP_FILES: Final[tuple[str, ...]] = (
    "nvspeed-stderr.log",
    "nvspeed-evidence",
    "nvspeed-cli-stdout",
    "nvspeed-ready",
    "nvspeed-print-stderr.log",
    "nvspeed-print-stdout.log",
    "nvspeed-notemp-stderr.log",
)
TEST_TMP_PATTERNS: Final[tuple[str, ...]] = (
    "nvspeed-write-*",
    "nvspeed-ftrunc-*",
    "nvspeed-pwrite-*",
    "nvspeed-puts0-*",
    "nvspeed-puts1-*",
    "nvspeed-puts2-*",
)
GROUP_EXTRA_FLAGS: Final[dict[tuple[str, ...], tuple[str, ...]]] = {
    ("unit", "nvspeed-print"): ("-Wno-analyzer-fd-leak",),
    ("integration", "nvspeed-print"): ("-Wno-analyzer-fd-leak",),
    ("integration", "nvspeed-notemp"): (
        "-Wno-unused-function",
        "-Wno-unused-variable",
        "-Wno-analyzer-fd-leak",
    ),
}
TEST_HEADERS: Final[tuple[str, ...]] = (
    "config.h",
    "macros.h",
    "lib/binaryfs/binaryfs.h",
    "nvspeed.c",
    "nvspeed-print.c",
    "test/include/test.h",
    "test/include/fake_nvml.h",
    "test/include/nvspeed_fixture.h",
    "test/include/nvspeed_print_fixture.h",
    "test/include/nvspeed_notemp_fixture.h",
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
PROFILES: Final[frozenset[str]] = frozenset({"dev", "release"})
# Test binaries are short-lived and never shipped: keep the production flags
# (including -flto/-fanalyzer) for real builds, but drop the expensive ones
# here so a test compile does not spawn a multi-GB lto1 or analyzer process.
TEST_DROP_FLAGS: Final[frozenset[str]] = frozenset({"-flto", "-fanalyzer"})
DEV_DROP_FLAGS: Final[frozenset[str]] = frozenset({"-flto", "-fanalyzer", "-march=native"})
COVERAGE_DROP_FLAGS: Final[frozenset[str]] = frozenset({"-O2", "-flto", "-fanalyzer", "-march=native"})
COVERAGE_EXTRA_FLAGS: Final[tuple[str, ...]] = ("-O0", "-g", "--coverage")
COVERAGE_DEFINES: Final[tuple[str, ...]] = ("-DNVSPEED_TEST_GCOV=1",)
COVERAGE_FILTERS: Final[tuple[str, ...]] = ("nvspeed\\.c$", "nvspeed-print\\.c$")
LEGACY_NVML_BIN_DIR: Final[Path] = Path(".test/bin-legacy-nvml")
LEGACY_NVML_BUILD_DIR: Final[Path] = Path(".test/obj-legacy-nvml")
LEGACY_NVML_NINJA: Final[str] = ".test/legacy-nvml/build.ninja"
LEGACY_NVML_CONFIG: Final[Path] = Path(".test/legacy-nvml/config.h")
LEGACY_NVML_DEFINE_PATTERN: Final[re.Pattern[str]] = re.compile(
    r"(?m)^([ \t]*#[ \t]*define[ \t]+USE_NVML_DEVICEGETTEMPERATUREV[ \t]+)1([ \t]*)$"
)
COVERAGE_BIN_DIR: Final[Path] = Path(".coverage/bin")
COVERAGE_BUILD_DIR: Final[Path] = Path(".coverage/obj")
COVERAGE_NINJA: Final[str] = "build-coverage.ninja"
SAFETY_SOURCES: Final[tuple[str, ...]] = ("nvspeed.c", "nvspeed-print.c")
SAFETY_CHECKS: Final[str] = "-*,clang-analyzer-*"
# GCC-only flag in the compile database that clang (and thus clang-tidy) rejects.
SAFETY_REMOVED_ARGS: Final[tuple[str, ...]] = ("-fanalyzer",)
SANITIZER_DROP_FLAGS: Final[frozenset[str]] = frozenset({"-flto", "-fanalyzer", "-march=native"})
SANITIZER_EXTRA_FLAGS: Final[tuple[str, ...]] = (
    "-O1",
    "-g",
    "-fno-omit-frame-pointer",
    "-fsanitize=address,undefined",
)
SANITIZER_BIN_DIR: Final[Path] = Path(".sanitize/bin")
SANITIZER_BUILD_DIR: Final[Path] = Path(".sanitize/obj")
SANITIZER_NINJA: Final[str] = "build-asan-ubsan.ninja"
# gcovr's JSON intermediate format carries no branch numbers, so branches from
# the same source line compiled into several translation units (every unit test
# includes nvspeed.c) cannot be merged: each TU's copy is counted separately.
# The classic text format keeps branch numbers. Dropping --all-blocks also drops
# block ids, which differ between the binaryfs and legacy-text builds of
# nv_mainloop/nv_cleanup and would defeat the merge the same way.
GCOV_WRAPPER: Final[str] = """\
#!/usr/bin/env python3
import subprocess
import sys

DROP = {"--json-format", "--conditions", "--all-blocks"}


def main() -> int:
    args = [arg for arg in sys.argv[1:] if arg not in DROP]
    return subprocess.call(["gcov", *args])


if __name__ == "__main__":
    sys.exit(main())
"""
PROFILE_ENV: Final[str] = "NVSPEED_PROFILE"
CCACHE_ENV: Final[str] = "NVSPEED_CCACHE"
TMPDIR_ENV: Final[str] = "NVSPEED_TEST_TMPDIR"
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
STATIC_TEST_DEF_PATTERN: Final[re.Pattern[str]] = re.compile(
    r"(?m)^static\s+int\s*\n(test_spec_[A-Za-z0-9_]+)\s*\("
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


@dataclass(frozen=True)
class AnchorCoverage:
    tests: tuple[str, ...] = ()
    exemption: str = ""


def covered(*tests: str) -> AnchorCoverage:
    return AnchorCoverage(tests)


def exempt(reason: str) -> AnchorCoverage:
    return AnchorCoverage((), reason)


@dataclass(frozen=True)
class TestCase:
    source: Path
    function: str


@dataclass(frozen=True)
class TestGroup:
    key: tuple[str, ...]
    cases: tuple[TestCase, ...]
    bin_root: Path = Path(".test/bin")
    build_root: Path = Path(".test/obj")

    @property
    def slug(self) -> str:
        return "-".join(self.key)

    @property
    def runner(self) -> Path:
        return Path("test/gen") / self.slug / "runner.c"

    @property
    def binary(self) -> Path:
        return self.bin_root / self.slug

    @property
    def object_dir(self) -> Path:
        return self.build_root / self.slug


def relocate_groups(
    groups: Sequence[TestGroup], bin_root: Path, build_root: Path
) -> tuple[TestGroup, ...]:
    return tuple(TestGroup(group.key, group.cases, bin_root, build_root) for group in groups)


def case_function(case: TestCase) -> str:
    return case.function


def group_slug(group: TestGroup) -> str:
    return group.slug


def discover_test_groups(root: Path) -> tuple[TestGroup, ...]:
    test_root = root / "test"
    grouped: dict[tuple[str, ...], list[TestCase]] = {}
    for kind in ("unit", "integration"):
        base = test_root / kind
        if not base.is_dir():
            continue
        for path in sorted(base.rglob("*.c")):
            rel = path.relative_to(test_root)
            parts = rel.parts
            if len(parts) < 4 or parts[0] != kind or "." in parts[-2]:
                raise ValueError(f"invalid test path: {rel}")
            text = path.read_text(encoding="utf-8")
            definitions = [
                cast(str, match.group(1))
                for match in TEST_DEF_PATTERN.finditer(text)
            ]
            expected_function = f"test_spec_{path.stem}"
            if len(definitions) != 1 or definitions[0] != expected_function:
                raise ValueError(f"expected one matching test_spec function: {rel}")
            if STATIC_TEST_DEF_PATTERN.search(text):
                raise ValueError(f"test function must not be static: {rel}")
            key = parts[:-1]
            grouped.setdefault(key, []).append(
                TestCase(path.relative_to(root), definitions[0])
            )
    groups = [
        TestGroup(key, tuple(sorted(cases, key=case_function)))
        for key, cases in grouped.items()
    ]
    return tuple(sorted(groups, key=group_slug))


def write_generated_runners(
    root: Path, groups: Sequence[TestGroup] | None = None
) -> None:
    selected = discover_test_groups(root) if groups is None else groups
    for group in selected:
        lines = ['#include "test.h"', "", "#include <signal.h>", ""]
        for case in group.cases:
            lines.append(f"int {case.function}(void);")
        lines.extend(
            [
                "",
                "int",
                "main(void)",
                "{",
                "\tstruct sigaction saved_term;",
                "\tstruct sigaction saved_int;",
                "\tstruct sigaction saved_hup;",
                "\tstruct sigaction saved_quit;",
                "\tstruct sigaction saved_pipe;",
                "",
                "\tsetvbuf(stdout, NULL, _IONBF, 0);",
                "\t(void)sigaction(SIGTERM, NULL, &saved_term);",
                "\t(void)sigaction(SIGINT, NULL, &saved_int);",
                "\t(void)sigaction(SIGHUP, NULL, &saved_hup);",
                "\t(void)sigaction(SIGQUIT, NULL, &saved_quit);",
                "\t(void)sigaction(SIGPIPE, NULL, &saved_pipe);",
            ]
        )
        for case in group.cases:
            lines.append(f"\tT_RUN({case.function});")
        lines.extend(
            [
                "\t(void)sigaction(SIGTERM, &saved_term, NULL);",
                "\t(void)sigaction(SIGINT, &saved_int, NULL);",
                "\t(void)sigaction(SIGHUP, &saved_hup, NULL);",
                "\t(void)sigaction(SIGQUIT, &saved_quit, NULL);",
                "\t(void)sigaction(SIGPIPE, &saved_pipe, NULL);",
                f'\tputs("{group.slug} tests: PASS");',
                "\treturn 0;",
                "}",
            ]
        )
        runner = root / group.runner
        runner.parent.mkdir(parents=True, exist_ok=True)
        content = "\n".join(lines) + "\n"
        if not runner.exists() or runner.read_text(encoding="utf-8") != content:
            runner.write_text(content, encoding="utf-8")


ANCHOR_COVERAGE: Final[dict[str, AnchorCoverage]] = {
    "spec_global_nv_ts": exempt("state-only global; covered by nv_step and mainloop tests"),
    "spec_nv_nvmlDeviceGetTemperature": covered(
        "test_spec_nv_nvmlDeviceGetTemperature_success",
        "test_spec_nv_nvmlDeviceGetTemperature_failure",
    ),
    "spec_global_nv_temptospeed": exempt("configuration global; covered by mode setup and mainloop tests"),
    "spec_type_nv_ty": exempt("type declaration; exercised by all device-state tests"),
    "spec_global_nv": exempt("device array global; covered by init and mainloop tests"),
    "spec_global_nv_device_count": exempt("count global; covered by init and mainloop tests"),
    "spec_global_nv_inited": exempt("init flag global; covered by init and cleanup tests"),
    "spec_global_nv_ret": exempt("NVML status global; covered by failure-path tests"),
    "spec_global_nv_quit": exempt("quit flag global; covered by mainloop stop tests"),
    "spec_nv_mode_cleanup": covered(
        "test_spec_nv_cleanup_side_effects", "test_spec_nv_cleanup_noinit"
    ),
    "spec_nv_cleanup": covered(
        "test_spec_nv_cleanup_side_effects",
        "test_spec_nv_cleanup_noinit",
        "test_spec_nv_cleanup_policy_restore_failure",
        "test_spec_nv_cleanup_null_devices",
    ),
    "spec_nv_exit": covered(
        "test_spec_nv_exit_status_and_diagnostics", "test_spec_nv_exit_errno_diagnostics"
    ),
    "spec_nv_sig_handler": covered(
        "test_spec_signal_lock_integration", "test_spec_main_cli_modes"
    ),
    "spec_nv_sig_setup": covered("test_spec_nv_sig_setup_installs_handlers"),
    "spec_nv_init": covered(
        "test_spec_nv_init_success",
        "test_spec_nv_init_failure_paths",
        "test_spec_nv_init_zero_devices",
    ),
    "spec_nv_step": covered("test_spec_nv_step_all_paths"),
    "spec_global_global_bfs_temp": exempt("binaryfs writer handle; covered by mainloop temp tests"),
    "spec_global_global_fd_temp": exempt("file-descriptor global; covered by temp init/write tests"),
    "spec_global_global_temp_old_sz": exempt("length global; covered by temp write tests"),
    "spec_nv_temp_bfs_write": covered(
        "test_spec_nv_mainloop_max_temp_write",
        "test_spec_nv_mainloop_max_temp_decrease",
    ),
    "spec_c_utoa_lt3_p": covered("test_spec_c_utoa_lt3_p_boundaries"),
    "spec_nv_temp_init": covered(
        "test_spec_nv_temp_init_success",
        "test_spec_nv_temp_init_open_failure",
        "test_spec_nv_temp_init_chmod_failure",
    ),
    "spec_nv_temp_write": covered(
        "test_spec_nv_temp_write_999_boundary",
        "test_spec_nv_temp_write_ftruncate_failure",
        "test_spec_nv_temp_write_pwrite_failure",
        "test_spec_nv_temp_write_length_boundaries",
    ),
    "spec_nv_mainloop": covered(
        "test_spec_nv_mainloop_immediate_increase",
        "test_spec_nv_mainloop_unchanged_speed_skip",
        "test_spec_nv_mainloop_rampdown",
        "test_spec_nv_mainloop_curve_indexing",
        "test_spec_nv_mainloop_multi_fan",
        "test_spec_nv_mainloop_max_temp_write",
        "test_spec_nv_mainloop_immediate_quit",
        "test_spec_nv_mainloop_fatal_paths",
        "test_spec_nv_mainloop_multidev_temp_failure",
        "test_spec_nv_mainloop_set_speed_partial_failure",
        "test_spec_nv_mainloop_per_device_skip",
        "test_spec_nv_mainloop_max_temp_decrease",
        "test_spec_nv_mainloop_curve_boundaries",
        "test_spec_nv_mainloop_zero_fans",
        "test_spec_multi_device_no_temp_output",
        "test_spec_mainloop_temp_failure_no_temp",
        "test_spec_signal_lock_integration",
        "test_spec_e2e_temp_enabled",
    ),
    "spec_nv_puts_len": covered(
        "test_spec_nv_puts_len_zero_length",
        "test_spec_nv_puts_len_excl_collision",
        "test_spec_nv_puts_len_write_and_close_failures",
    ),
    "spec_nv_mode_setup": covered(
        "test_spec_nv_mode_setup_success_curves", "test_spec_nv_mode_setup_failure_paths"
    ),
    "spec_global_usage": covered("test_spec_main_cli_modes"),
    "spec_main_nvspeed": covered("test_spec_main_cli_modes", "test_spec_e2e_temp_enabled"),
    "spec_macro_table_len": covered("test_spec_print_table_exact_output"),
    "spec_macro_FAN_CURVE_MEDIUM": covered("test_spec_find_curve_selections"),
    "spec_macro_FAN_CURVE_HIGH": covered("test_spec_find_curve_selections"),
    "spec_print_table_nvspeed_print": covered(
        "test_spec_print_table_exact_output", "test_spec_print_table_out_of_range_speed"
    ),
    "spec_find_curve_nvspeed_print": covered(
        "test_spec_find_curve_selections",
        "test_spec_find_curve_error_paths",
        "test_spec_find_curve_truncated_name",
    ),
    "spec_main_nvspeed_print": covered(
        "test_spec_main_print_success", "test_spec_main_print_missing_curve"
    ),
    "spec_macro_DBG": covered("test_spec_macros_value_preserving"),
    "spec_macro_ASSERT_FUNC": covered("test_spec_macros_value_preserving"),
    "spec_macro_DIE_GRACEFUL": covered(
        "test_spec_nv_init_failure_paths",
        "test_spec_nv_temp_init_open_failure",
        "test_spec_nv_temp_init_chmod_failure",
        "test_spec_nv_mainloop_fatal_paths",
    ),
    "spec_macro_HAS_BUILTIN": exempt("preprocessor capability probe; compile-time only"),
    "spec_macro_likely": covered("test_spec_macros_value_preserving"),
    "spec_macro_unlikely": covered("test_spec_macros_value_preserving"),
    "spec_macro_HAVE_NANOSLEEP": covered("test_spec_macros_value_preserving"),
    "spec_macro_HAS_ATTRIBUTE": exempt("preprocessor capability probe; compile-time only"),
    "spec_macro_LEN": covered("test_spec_macros_value_preserving"),
    "spec_macro_S_LITERAL": covered(
        "test_spec_nv_mode_setup_success_curves", "test_spec_nv_mode_setup_failure_paths"
    ),
    "spec_macro_S_LEN": covered("test_spec_macros_value_preserving"),
    "spec_macro_ATTR_INLINE_": exempt("compile-time keyword selection; no runtime behavior"),
    "spec_macro_ATTR_INLINE": exempt("compile-time keyword selection; no runtime behavior"),
    "spec_macro_NVSPEED_ASSERT": covered("test_spec_macros_assert_gating"),
}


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


def profile() -> str:
    value = os.environ.get(PROFILE_ENV, "release")
    if value not in PROFILES:
        raise ValueError(f"{PROFILE_ENV} must be one of {', '.join(sorted(PROFILES))}")
    return value


def ccache_launcher() -> list[str]:
    if os.environ.get(CCACHE_ENV, "1") == "0":
        return []
    name = os.environ.get("CCACHE", "ccache")
    path = shutil.which(name)
    return [path] if path else []


def c_string(value: str) -> str:
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'


def test_tmpdir() -> Path:
    value = os.environ.get(TMPDIR_ENV)
    if value:
        path = Path(value)
        path.mkdir(parents=True, exist_ok=True)
        return path.resolve()
    return Path(tempfile.mkdtemp(prefix=f"nvspeed-tests-{os.getuid()}-")).resolve()


def build_flags(selected_profile: str) -> tuple[list[str], list[str], list[str]]:
    cflags = env_tokens("CFLAGS")
    if selected_profile == "release":
        cflags.extend(BASE_CFLAGS)
    else:
        cflags.extend(flag for flag in BASE_CFLAGS if flag not in DEV_DROP_FLAGS)
        cflags.append("-DENABLE_ASSERTS")
    return cflags, ["-Ilib/binaryfs", *env_tokens("CPPFLAGS")], env_tokens("LDFLAGS")


def ensure_config(root: Path) -> None:
    config = root / "config.h"
    if config.exists():
        return
    source = root / "config.def.h"
    if not source.is_file():
        raise FileNotFoundError(f"missing {source}")
    shutil.copyfile(source, config)


def write_compdb(root: Path) -> None:
    """Export ninja's compile database for clangd/LSP."""
    result = subprocess.run(
        ("ninja", "-t", "compdb", "cc", "cctest"),
        cwd=root,
        check=True,
        capture_output=True,
        text=True,
    )
    path = root / "compile_commands.json"
    if not path.exists() or path.read_text(encoding="utf-8") != result.stdout:
        path.write_text(result.stdout, encoding="utf-8")


def write_ninja(
    root: Path,
    compiler: Sequence[str],
    launcher: Sequence[str],
    cflags: Sequence[str],
    cppflags: Sequence[str],
    ldflags: Sequence[str],
    tmpdir: Path,
    *,
    ninja_name: str = "build.ninja",
    groups: Sequence[TestGroup] | None = None,
    production: bool = True,
    write_db: bool = True,
) -> None:
    selected = discover_test_groups(root) if groups is None else groups
    write_generated_runners(root, selected)
    test_flags = [
        flag
        for flag in cflags
        if not flag.startswith("-DNDEBUG") and flag not in TEST_DROP_FLAGS
    ] + [
        "-DENABLE_ASSERTS",
        f"-DNVSPEED_TEST_TMPDIR={c_string(str(tmpdir))}",
        "-Wno-analyzer-fd-leak",
        "-Wno-analyzer-malloc-leak",
    ]
    test_deps = " ".join(TEST_HEADERS)
    lines = [
        "ninja_required_version = 1.11",
        f"cc = {ninja_value(compiler)}",
        f"launcher = {ninja_value(launcher) + ' ' if launcher else ''}",
        f"cflags = {ninja_value(cflags)}",
        f"linkflags = {ninja_value(cflags)}",
        f"cppflags = {ninja_value(cppflags)}",
        f"ldflags = {ninja_value(ldflags)}",
        "",
        "rule cc",
        "  command = $launcher$cc -c $src -o $out $cflags $cppflags",
        "  description = CC $out",
        "",
        "rule cctest",
        "  command = $launcher$cc -I. -I test/include -c $src -o $out $cflags $cppflags",
        "  description = CC $out",
        "",
        "rule link",
        "  command = $cc -o $out $in $linkflags $cppflags $ldflags",
        "  description = LINK $out",
        "",
        "rule clean",
        "  command = rm -f $files",
        "  description = CLEAN $out",
        "",
    ]
    objects: list[str] = []
    products: list[str] = []
    if production:
        objects = ["nvspeed.o", "nvspeed-print.o"]
        products = ["nvspeed", "nvspeed-print", *objects]
        lines.extend(
            [
                "build nvspeed.o: cc nvspeed.c | config.h macros.h lib/binaryfs/binaryfs.h",
                "  src = nvspeed.c",
                "build nvspeed: link nvspeed.o",
                "build nvspeed-print.o: cc nvspeed-print.c | config.h macros.h",
                "  src = nvspeed-print.c",
                "build nvspeed-print: link nvspeed-print.o | nvspeed",
            ]
        )
    test_objects: list[str] = []
    group_binaries: list[str] = []
    for group in selected:
        flags = list(test_flags) + list(GROUP_EXTRA_FLAGS.get(group.key[:2], ()))
        group_objects: list[str] = []
        for case in group.cases:
            obj = group.object_dir / f"{case.source.stem}.o"
            group_objects.append(str(obj))
            test_objects.append(str(obj))
            lines.extend(
                [
                    f"build {obj}: cctest {case.source} | {test_deps}",
                    f"  src = {case.source}",
                    f"  cflags = {ninja_value(flags)}",
                ]
            )
        runner_obj = group.object_dir / "runner.o"
        group_objects.append(str(runner_obj))
        test_objects.append(str(runner_obj))
        lines.extend(
            [
                f"build {runner_obj}: cctest {group.runner} | test/include/test.h",
                f"  src = {group.runner}",
                f"  cflags = {ninja_value(flags)}",
                f"build {group.binary}: link {' '.join(group_objects)}",
                f"  linkflags = {ninja_value(flags)}",
            ]
        )
        group_binaries.append(str(group.binary))
    clean_files = " ".join((*products, *test_objects, *group_binaries))
    lines.extend(
        [
            "",
            "build test-binaries: phony " + " ".join(group_binaries),
        ]
    )
    if production:
        lines.extend(
            [
                "build build: phony nvspeed nvspeed-print",
                "build all: phony nvspeed nvspeed-print " + " ".join(group_binaries),
            ]
        )
    lines.extend(
        [
            "",
            "build clean: clean",
            f"  files = {clean_files}",
            "build distclean: clean",
            f"  files = {clean_files} {ninja_name} .ninja_deps .ninja_log",
        ]
    )
    content = "\n".join(lines) + "\n"
    path = root / ninja_name
    if not path.exists() or path.read_text(encoding="utf-8") != content:
        path.write_text(content, encoding="utf-8")
    if write_db:
        write_compdb(root)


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


def run_ninja(root: Path, ninja: str, target: str, ninja_file: str = "build.ninja") -> int:
    return run_status([ninja, "-f", ninja_file, target], root)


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


def run_groups(root: Path, groups: Sequence[TestGroup], label: str) -> int:
    total_ok = 0
    total_pass = 0
    for group in groups:
        binary = str(group.binary)
        print(f"=== {binary} ===", flush=True)
        code, ok_lines, pass_lines = run_binary(root, binary)
        total_ok += ok_lines
        total_pass += pass_lines
        if code != 0:
            print(f"build.py: {binary} failed with exit code {code}", file=sys.stderr)
            return code
    print(
        f"{label} summary: {len(groups)} binaries, {total_ok} ok lines, "
        f"{total_pass} PASS lines",
        flush=True,
    )
    return 0


def run_tests(root: Path) -> int:
    return run_groups(root, discover_test_groups(root), "test")


def run_tooling_tests(root: Path) -> int:
    return run_status(
        [
            sys.executable,
            "-m",
            "unittest",
            "discover",
            "-s",
            "test/tooling",
            "-t",
            "test/tooling",
        ],
        root,
    )


def legacy_nvml_config(root: Path) -> Path:
    """Write the config.h variant that selects the legacy NVML temperature API."""
    text = (root / "config.h").read_text(encoding="utf-8")
    rewritten, count = LEGACY_NVML_DEFINE_PATTERN.subn(r"\g<1>0\g<2>", text)
    if count != 1:
        raise ValueError(
            "config.h: expected one USE_NVML_DEVICEGETTEMPERATUREV definition"
        )
    path = root / LEGACY_NVML_CONFIG
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rewritten, encoding="utf-8")
    return path


def run_legacy_nvml(root: Path, ninja: str) -> int:
    variant_config = legacy_nvml_config(root)
    cflags, cppflags, ldflags = build_flags(profile())
    cppflags = ["-include", str(variant_config), *cppflags]
    tmp_root = test_tmpdir()
    groups = relocate_groups(
        discover_test_groups(root), LEGACY_NVML_BIN_DIR, LEGACY_NVML_BUILD_DIR
    )
    write_ninja(
        root,
        compiler_tokens(),
        ccache_launcher(),
        cflags,
        cppflags,
        ldflags,
        tmp_root,
        ninja_name=LEGACY_NVML_NINJA,
        groups=groups,
        production=False,
        write_db=False,
    )
    shutil.rmtree(root / LEGACY_NVML_BUILD_DIR, ignore_errors=True)
    shutil.rmtree(root / LEGACY_NVML_BIN_DIR, ignore_errors=True)
    code = run_ninja(root, ninja, "test-binaries", LEGACY_NVML_NINJA)
    try:
        if code != 0:
            return code
        return run_groups(root, groups, "test-legacy-nvml")
    finally:
        cleanup_test_tmpdir(tmp_root)


def cleanup_test_tmpdir(tmpdir: Path) -> None:
    if not os.environ.get(TMPDIR_ENV):
        shutil.rmtree(tmpdir, ignore_errors=True)
        return
    try:
        os.chmod(tmpdir, 0o755)
    except OSError:
        pass
    for name in TEST_TMP_DIRS:
        shutil.rmtree(tmpdir / name, ignore_errors=True)
    for name in TEST_TMP_FILES:
        (tmpdir / name).unlink(missing_ok=True)
    for pattern in TEST_TMP_PATTERNS:
        for path in tmpdir.glob(pattern):
            path.unlink(missing_ok=True)


def coverage_flags() -> list[str]:
    flags = [flag for flag in BASE_CFLAGS if flag not in COVERAGE_DROP_FLAGS]
    flags.extend(COVERAGE_EXTRA_FLAGS)
    return flags


def sanitizer_flags() -> list[str]:
    flags = [flag for flag in BASE_CFLAGS if flag not in SANITIZER_DROP_FLAGS]
    flags.extend(SANITIZER_EXTRA_FLAGS)
    return flags


def gcov_wrapper(root: Path) -> Path:
    wrapper = root / COVERAGE_BUILD_DIR / "gcov-wrapper.py"
    wrapper.parent.mkdir(parents=True, exist_ok=True)
    wrapper.write_text(GCOV_WRAPPER, encoding="utf-8")
    wrapper.chmod(0o755)
    return wrapper


def gcovr_report(root: Path) -> int:
    gcovr = shutil.which("gcovr")
    if gcovr is None:
        print("build.py: gcovr not found in PATH", file=sys.stderr)
        return 1
    argv = [
        gcovr,
        "--root",
        str(root),
        "--gcov-executable",
        str(gcov_wrapper(root)),
        "--branch",
        "--merge-lines",
        "--txt",
        "--txt-metric",
        "branch",
        "--print-summary",
    ]
    for pattern in COVERAGE_FILTERS:
        argv.extend(("--filter", pattern))
    return run_status(argv, root)


def run_coverage(root: Path, ninja: str) -> int:
    cflags = coverage_flags()
    cppflags = [*COVERAGE_DEFINES, "-Ilib/binaryfs", *env_tokens("CPPFLAGS")]
    ldflags = env_tokens("LDFLAGS")
    tmp_root = test_tmpdir()
    groups = relocate_groups(
        discover_test_groups(root),
        COVERAGE_BIN_DIR,
        COVERAGE_BUILD_DIR,
    )
    write_ninja(
        root,
        compiler_tokens(),
        (),
        cflags,
        cppflags,
        ldflags,
        tmp_root,
        ninja_name=COVERAGE_NINJA,
        groups=groups,
        production=False,
        write_db=False,
    )
    shutil.rmtree(root / COVERAGE_BUILD_DIR, ignore_errors=True)
    shutil.rmtree(root / COVERAGE_BIN_DIR, ignore_errors=True)
    code = run_ninja(root, ninja, "test-binaries", COVERAGE_NINJA)
    try:
        if code != 0:
            return code
        for group in groups:
            binary = str(group.binary)
            print(f"=== {binary} ===", flush=True)
            code, _, _ = run_binary(root, binary)
            if code != 0:
                print(f"build.py: {binary} failed with exit code {code}", file=sys.stderr)
                return code
        return gcovr_report(root)
    finally:
        cleanup_test_tmpdir(tmp_root)


def run_safety(root: Path) -> int:
    tidy = shutil.which("clang-tidy")
    if tidy is None:
        print("build.py: clang-tidy not found in PATH", file=sys.stderr)
        return 1
    compdb = root / "compile_commands.json"
    if shutil.which("ninja") is not None and (root / "build.ninja").exists():
        write_compdb(root)
    elif not compdb.exists():
        print(
            "build.py: compile_commands.json missing; run a build first",
            file=sys.stderr,
        )
        return 1
    return run_status(
        [
            tidy,
            "-p",
            ".",
            f"--checks={SAFETY_CHECKS}",
            *(f"--removed-arg={arg}" for arg in SAFETY_REMOVED_ARGS),
            *SAFETY_SOURCES,
        ],
        root,
    )


def run_sanitizers(root: Path, ninja: str) -> int:
    cflags = sanitizer_flags()
    cppflags = ["-Ilib/binaryfs", *env_tokens("CPPFLAGS")]
    ldflags = env_tokens("LDFLAGS")
    tmp_root = test_tmpdir()
    groups = relocate_groups(
        tuple(group for group in discover_test_groups(root) if group.key[0] == "unit"),
        SANITIZER_BIN_DIR,
        SANITIZER_BUILD_DIR,
    )
    write_ninja(
        root,
        compiler_tokens(),
        (),
        cflags,
        cppflags,
        ldflags,
        tmp_root,
        ninja_name=SANITIZER_NINJA,
        groups=groups,
        production=False,
        write_db=False,
    )
    shutil.rmtree(root / SANITIZER_BUILD_DIR, ignore_errors=True)
    shutil.rmtree(root / SANITIZER_BIN_DIR, ignore_errors=True)
    code = run_ninja(root, ninja, "test-binaries", SANITIZER_NINJA)
    try:
        if code != 0:
            return code
        for group in groups:
            binary = str(group.binary)
            print(f"=== {binary} ===", flush=True)
            code, _, _ = run_binary(root, binary)
            if code != 0:
                print(f"build.py: {binary} failed with exit code {code}", file=sys.stderr)
                return code
        return 0
    finally:
        cleanup_test_tmpdir(tmp_root)


def spec_check(root: Path) -> int:
    groups = discover_test_groups(root)
    write_generated_runners(root, groups)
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
    legacy_sources = sorted((root / "tests").glob("*.c"))
    if legacy_sources:
        problems.append(
            "legacy test sources present: "
            + ", ".join(str(path.relative_to(root)) for path in legacy_sources)
        )
    test_defs = {case.function for group in groups for case in group.cases}
    test_runs: set[str] = set()
    for group in groups:
        runner_text = (root / group.runner).read_text(encoding="utf-8")
        runs = [
            cast(str, match.group(1))
            for match in TEST_RUN_PATTERN.finditer(runner_text)
        ]
        expected = [case.function for case in group.cases]
        if sorted(runs) != sorted(expected) or len(runs) != len(expected):
            problems.append(f"{group.runner}: runner calls do not match cases")
        test_runs.update(runs)
    missing_runs = sorted(test_defs - test_runs)
    missing_defs = sorted(test_runs - test_defs)
    if missing_runs:
        problems.append("tests without T_RUN: " + ", ".join(missing_runs))
    if missing_defs:
        problems.append("T_RUN calls without tests: " + ", ".join(missing_defs))
    anchor_set = set(anchors)
    expected_anchors = set(ANCHOR_COVERAGE)
    unmapped = sorted(anchor_set - expected_anchors)
    stale = sorted(expected_anchors - anchor_set)
    if unmapped:
        problems.append("anchors without coverage mapping: " + ", ".join(unmapped))
    if stale:
        problems.append("coverage mappings without anchors: " + ", ".join(stale))
    mapped = 0
    exempted = 0
    for anchor in sorted(anchor_set & expected_anchors):
        coverage = ANCHOR_COVERAGE[anchor]
        if bool(coverage.tests) == bool(coverage.exemption):
            problems.append(f"{anchor}: expected exactly one of tests or exemption")
            continue
        if coverage.exemption:
            exempted += 1
            continue
        mapped += 1
        for test in coverage.tests:
            if test not in test_defs:
                problems.append(f"{anchor}: mapped test not defined: {test}")
            if test not in test_runs:
                problems.append(f"{anchor}: mapped test not run: {test}")
    if problems:
        for problem in problems:
            print(problem, file=sys.stderr)
        return 1
    print(
        f"spec-check: {len(anchors)} anchors ({mapped} mapped, {exempted} exempt), "
        f"{len(test_defs)} test functions, {len(test_runs)} T_RUN calls: PASS"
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
        if command == "coverage":
            ensure_config(root)
            ninja = shutil.which("ninja")
            if ninja is None:
                print("build.py: ninja not found in PATH", file=sys.stderr)
                return 1
            return run_coverage(root, ninja)
        if command == "safety":
            ensure_config(root)
            return run_safety(root)
        if command == "asan-ubsan":
            ensure_config(root)
            ninja = shutil.which("ninja")
            if ninja is None:
                print("build.py: ninja not found in PATH", file=sys.stderr)
                return 1
            return run_sanitizers(root, ninja)
        if command == "test-legacy-nvml":
            ensure_config(root)
            ninja = shutil.which("ninja")
            if ninja is None:
                print("build.py: ninja not found in PATH", file=sys.stderr)
                return 1
            return run_legacy_nvml(root, ninja)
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
        selected_profile = profile()
        cflags, cppflags, ldflags = build_flags(selected_profile)
        tmp_root = test_tmpdir()
        write_ninja(
            root,
            compiler_tokens(),
            ccache_launcher(),
            cflags,
            cppflags,
            ldflags,
            tmp_root,
        )
        if command == "build":
            return run_ninja(root, ninja, "build")
        if command == "test":
            code = run_ninja(root, ninja, "test-binaries")
            result = code if code != 0 else run_tests(root)
            if result == 0:
                result = run_tooling_tests(root)
            cleanup_test_tmpdir(tmp_root)
            return result
        if command == "all":
            return run_ninja(root, ninja, "all")
        if command == "clean":
            code = run_ninja(root, ninja, "clean")
            if code == 0:
                shutil.rmtree(root / ".test", ignore_errors=True)
            return code
        if command == "distclean":
            code = run_ninja(root, ninja, "distclean")
            if code != 0:
                return code
            shutil.rmtree(root / ".test", ignore_errors=True)
            shutil.rmtree(root / ".coverage", ignore_errors=True)
            (root / ".ninja_log").unlink(missing_ok=True)
            (root / ".ninja_deps").unlink(missing_ok=True)
            return 0
        return install(root, ninja)
    except (OSError, ValueError) as exc:
        print(f"build.py: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))

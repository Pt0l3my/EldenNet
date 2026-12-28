#!/usr/bin/env python3
"""ARCH §12.1's checks on eldennet.dll (part 6 of the first in-game build), run by CTest in the clang-cl build:

- the greps over its sources (src/eldennet): DllMain does nothing but start T1 (no file, lock, allocation, wait or load
  in it: ARCH §3.1), there is no detach branch (R14), every WINAPI, CALLBACK or extern "C" function's body starts with
  ffi_guard (R3), no cast of an address (ARCH §2.4: the `eldennet` module holds none), no hook library or ImGui renderer
  backend (R12), no IsEnableOnlineMode (ARCH §5.5); and every module the DLL links keeps en_dll_module's rules (no
  dynamic initialiser, no exit-time destructor: ARCH §3.1, §1.7), which the compiler enforces once CMake asks for them;
  and the DLL is entered through en-gal's entry.cpp, which leaves the C++ runtime alone as the process ends (§1.7);
- the built DLLs' exports (eldennet_instance_marker alone) and imports (the DLLs and functions of imports.allow, a
  reviewed list: no network, no process injection, no hook API), read with llvm-objdump.

    dll_checks.py --source src/eldennet [--module src/en-overlay] --objdump llvm-objdump --dll eldennet.dll
                  [--dll probe/eldennet.dll]

A --module (en-overlay, which the DLL links) gets every grep but DllMain's and the CMake rule's: it holds no DllMain.
"""
import argparse
import os
import re
import subprocess
import sys

FORBIDDEN_IN_DLLMAIN = re.compile(
    r"\b(LoadLibrary\w*|CreateFile\w*|ReadFile|WriteFile|Sleep\w*|WaitFor\w*|EnterCriticalSection|AcquireSRWLock\w*|"
    r"new|malloc|calloc|HeapAlloc|VirtualAlloc|std::string|std::vector|std::wstring|GetModuleFileName\w*|"
    r"CoInitialize\w*|RegOpenKey\w*|MessageBox\w*|printf|fopen|log)\b")
HOOKS = re.compile(r"\bMH_\w+|ImGui_Impl\w*|\bDetour\w*|minhook|kiero|polyhook|subhook|funchook", re.I)


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def body_after(text, start):
    """The text of the brace block that opens at or after `start`."""
    i = text.index("{", start)
    depth = 0
    for j in range(i, len(text)):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
            if depth == 0:
                return text[i + 1:j]
    raise ValueError("unbalanced braces")


def read_sources(src):
    files = []
    for folder, _, names in os.walk(src):
        if os.sep + "tests" in folder + os.sep:
            continue
        files += [os.path.join(folder, n) for n in names if n.endswith((".cpp", ".hpp"))]
    return {f: strip_comments(open(f, encoding="utf-8").read()) for f in sorted(files)}


def check_files(sources, src):
    failures = []
    for f, t in sources.items():
        rel = os.path.relpath(f, src)
        if "DLL_PROCESS_DETACH" in t or "DLL_THREAD_DETACH" in t:
            failures.append("%s: a detach branch (R14: there is none)" % rel)
        if re.search(r"\breinterpret_cast\b|\bstd::bit_cast\b", t):
            failures.append("%s: a cast of an address (ARCH §2.4: they live in en-gal's sys)" % rel)
        if HOOKS.search(t):
            failures.append("%s: a hook library's or a renderer backend's name (R12)" % rel)
        if "IsEnableOnlineMode" in t:
            failures.append("%s: IsEnableOnlineMode (ARCH §5.5)" % rel)
        # R3: a WINAPI, CALLBACK or extern "C" function's body starts with ffi_guard.
        for m in re.finditer(r'(?:\bWINAPI|\bCALLBACK|extern\s+"C")\s[^;{=]*?\)\s*noexcept\s*\{', t):
            body = " ".join(body_after(t, m.end() - 1).split())
            if not re.match(r"(return\s+)?en::proto::ffi_guard\(", body):
                failures.append("%s: an entry that does not start with ffi_guard (R3): %s" % (rel, m.group(0)[:80]))
        for m in re.finditer(r'(?:\bWINAPI|\bCALLBACK)\s+\w+\s*\([^)]*\)\s*\{', t):
            failures.append("%s: an entry that is not noexcept (R3): %s" % (rel, m.group(0)[:80]))
    return failures


def check_sources(src):
    failures = []
    sources = read_sources(src)
    dllmain = [(f, t) for f, t in sources.items() if re.search(r"\bDllMain\s*\(", t)]
    if len(dllmain) != 1:
        failures.append("DllMain is defined in %d files" % len(dllmain))
    for f, t in dllmain:
        m = re.search(r"BOOL\s+WINAPI\s+DllMain\s*\([^)]*\)\s*noexcept", t)
        if not m:
            failures.append("%s: DllMain is not BOOL WINAPI DllMain(...) noexcept" % f)
            continue
        body = body_after(t, m.end())
        stmts = " ".join(body.split())
        want = ("return en::proto::ffi_guard(en::proto::Component::DllMain, TRUE, [&] { if (reason == "
                "DLL_PROCESS_ATTACH) en::gal::sys::boot::on_attach(module, &eldennet::init_main); return TRUE; });")
        if stmts != want:
            failures.append("%s: DllMain's body is not the load contract's (ARCH §3.1): %s" % (f, stmts[:200]))
        bad = FORBIDDEN_IN_DLLMAIN.findall(body)
        if bad:
            failures.append("%s: DllMain calls %s" % (f, sorted(set(bad))))
    failures += check_files(sources, src)
    cmake = open(os.path.join(src, "CMakeLists.txt"), encoding="utf-8").read()
    for target in ("en_shell", "${target}"):
        if "en_dll_module(%s)" % target not in cmake:
            failures.append("CMakeLists.txt: %s does not keep en_dll_module's rules" % target)
    if "en_dll_entry(${target})" not in cmake:
        failures.append("CMakeLists.txt: the DLL is not entered through en_dll_entry (ARCH §1.7)")
    return failures


def read_allowlist(path):
    allowed = {}
    current = None
    for line in open(path, encoding="utf-8"):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        if line.startswith("[") and line.endswith("]"):
            current = line[1:-1].lower()
            allowed[current] = set()
        elif current is not None:
            allowed[current].add(line)
    return allowed


def check_binary(objdump, dll, allowed):
    failures = []
    out = subprocess.run([objdump, "-p", dll], capture_output=True, text=True, check=True).stdout
    exports = []
    in_exports = False
    for line in out.splitlines():
        if line.startswith("Export Table:"):
            in_exports = True
            continue
        if in_exports:
            m = re.match(r"^\s+\d+\s+0x[0-9a-f]+\s+(\S+)$", line)
            if m:
                exports.append(m.group(1))
            elif not line.strip():
                in_exports = False
    if exports != ["eldennet_instance_marker"]:
        failures.append("%s exports %s, not eldennet_instance_marker alone" % (os.path.basename(dll), exports))
    current = None
    imports = {}
    for line in out.splitlines():
        m = re.match(r"^\s+DLL Name: (\S+)", line)
        if m:
            current = m.group(1).lower()
            imports[current] = set()
            continue
        m = re.match(r"^\s+\d+\s+\d*\s*([A-Za-z_]\w*)$", line)
        if current is not None and m:
            imports[current].add(m.group(1))
    for name, funcs in sorted(imports.items()):
        if name not in allowed:
            failures.append("%s imports %s, which imports.allow does not list" % (os.path.basename(dll), name))
            continue
        extra = sorted(funcs - allowed[name])
        if extra:
            failures.append("%s imports from %s what imports.allow does not list: %s" %
                            (os.path.basename(dll), name, ", ".join(extra)))
    return failures, sum(len(v) for v in imports.values())


# The files that write into the game, each with its one export: the trials' (O268), and the one that hides the game's
# lines (O267). Only the DLL built to go with one may know it.
WRITERS = {"eldennet-trial.dll": "EldenNetTrial_Open", "eldennet-hand.dll": "EldenNetHand_Open"}
# The kinds of change that eldennet-hand.dll can make, each a source of its own whose mark stands in the file (hand.hpp):
# a file must have those it was built with and no other. A package's never has "lines" before the owner's yes (O267).
HAND_KIND = re.compile(rb"eldennet-hand kind: ([a-z]+)\0")
WRITER_WORDS = {dll: [w for name in (dll[:-4], export) for w in (name.encode(), name.encode("utf-16-le"))]
                for dll, export in WRITERS.items()}
# What such a file itself may import has a list of its own, tests/imports.allow of its module; and whatever that list
# may come to say, never these:
WRITER_NEVER = re.compile(r"^(OpenProcess|CreateRemoteThread\w*|VirtualProtect\w*|VirtualAlloc\w*Ex|"
                          r"SetWindowsHook\w*|WinHttp\w*|FlushInstructionCache|MapViewOfFile\w*|DeleteFile\w*)$")
# The static C runtime brings LoadLibraryExW (its look for Windows' newer calls) and CreateFileW (its console) into any
# DLL, so these two are held to the file's own sources: no file, no library, no other program and no text of its own.
# en-ledger's belong to it: the ledger and its hands.
WRITER_SOURCES = {"en-trial": ("src", "win/dll.cpp", "include/en/trial/trial.hpp", "include/en/trial/director.hpp"),
                  "en-hand": ("win/dll.cpp", "win/kind.hpp", "win/lines.cpp", "win/turn.cpp", "include/en/hand/hand.hpp")}
LEDGER_SOURCES = ("../en-ledger/src", "../en-ledger/win", "../en-ledger/include/en/ledger")
WRITER_WRITES_NOT = re.compile(r"\b(LoadLibrary\w*|CreateFile\w*|WriteFile|fopen|fputs|printf|[io]?fstream|"
                               r"CreateProcess\w*|VirtualProtect\w*|OutputDebugString\w*)\b")


def knows_the_writer(dll):
    with open(dll, "rb") as f:
        data = f.read()
    return {name for name, words in WRITER_WORDS.items() if any(word in data for word in words)}


def exports_and_imports(objdump, dll):
    out = subprocess.run([objdump, "-p", dll], capture_output=True, text=True, check=True).stdout
    exports = re.findall(r"^\s+\d+\s+0x[0-9a-f]+\s+(\S+)$", out[out.find("Export Table:"):], re.M)
    imports, current = {}, None
    for line in out.splitlines():
        m = re.match(r"^\s+DLL Name: (\S+)", line)
        if m:
            current = imports.setdefault(m.group(1).lower(), set())
            continue
        m = re.match(r"^\s+\d+\s+\d*\s*([A-Za-z_]\w*)$", line)
        if current is not None and m:
            current.add(m.group(1))
    return exports, imports


def check_writer_sources(src):
    failures = []
    for part in WRITER_SOURCES[os.path.basename(os.path.normpath(src))] + LEDGER_SOURCES:
        at = os.path.join(src, part)
        files = [os.path.join(at, n) for n in sorted(os.listdir(at))] if os.path.isdir(at) else [at]
        for path in files:
            with open(path, encoding="utf-8") as f:
                found = sorted(set(WRITER_WRITES_NOT.findall(strip_comments(f.read()))))
            if found:
                failures.append("%s's %s names %s" % (os.path.basename(src), os.path.basename(path), found))
    return failures


def check_writer(objdump, dll, allowed):
    exports, imports = exports_and_imports(objdump, dll)
    failures = [] if exports == [WRITERS[os.path.basename(dll)]] else ["the writer exports %s" % exports]
    for name, funcs in sorted(imports.items()):
        if name not in allowed:
            failures.append("the writer imports %s" % name)
            continue
        if funcs - allowed[name]:
            failures.append("the writer imports %s from %s" % (sorted(funcs - allowed[name]), name))
        bad = sorted(f for f in funcs if WRITER_NEVER.match(f))
        if bad:
            failures.append("the writer imports %s" % bad)
    return failures


def check_kinds(dll, wanted):
    with open(dll, "rb") as f:
        found = sorted({m.decode() for m in HAND_KIND.findall(f.read())})
    return [] if found == sorted(wanted) else ["%s can change %s, not %s" % (dll, found, sorted(wanted))]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--source", required=True)
    parser.add_argument("--objdump", required=True)
    parser.add_argument("--module", action="append", default=[])
    parser.add_argument("--dll", action="append", default=[])
    parser.add_argument("--trial-dll", help="the eldennet.dll of the package of the trials (O268)")
    parser.add_argument("--hand-dll", action="append", default=[], help="an eldennet.dll that goes with eldennet-hand.dll")
    parser.add_argument("--hand-kinds", action="append", default=[], metavar="FILE=KIND,...",
                        help="an eldennet-hand.dll and the kinds of change it was built with")
    parser.add_argument("--writer", action="append", default=[], help="eldennet-trial.dll or eldennet-hand.dll itself")
    parser.add_argument("--writer-source", action="append", default=[], help="its module, src/en-trial or src/en-hand")
    args = parser.parse_args()
    failures = check_sources(args.source)
    for module in args.module:
        failures += check_files(read_sources(module), module)
    allowed = read_allowlist(os.path.join(args.source, "tests", "imports.allow"))
    for dll in args.dll:
        if knows_the_writer(dll):
            failures.append("%s knows a file that writes into the game: %s" % (dll, sorted(knows_the_writer(dll))))
    for dll, name in [(dll, "eldennet-trial.dll") for dll in [args.trial_dll] if dll] + [
            (dll, "eldennet-hand.dll") for dll in args.hand_dll]:
        known = sorted(knows_the_writer(dll))
        if known != [name]:
            failures.append("the eldennet.dll of %s knows %s, not its own file alone" % (name, known))
    if "WriteProcessMemory" in set().union(*allowed.values()):
        failures.append("imports.allow lists WriteProcessMemory, which the writers' own files alone may import (O268)")
    if len(args.writer) != len(args.writer_source):
        parser.error("each --writer needs its --writer-source, whose tests/ hold its import list")
    for writer, source in zip(args.writer, args.writer_source):
        failures += check_writer(args.objdump, writer, read_allowlist(os.path.join(source, "tests", "imports.allow")))
        failures += check_writer_sources(source)
    for pair in args.hand_kinds:
        dll, _, kinds = pair.rpartition("=")
        failures += check_kinds(dll, kinds.split(","))
    for dll in args.dll + args.hand_dll + [dll for dll in [args.trial_dll] if dll]:
        f, n = check_binary(args.objdump, dll, allowed)
        failures += f
        print("dll_checks: %s: %d imports" % (os.path.basename(os.path.dirname(dll)) + "/" + os.path.basename(dll), n))
    for f in failures:
        print("FAIL: %s" % f)
    print("PASS" if not failures else "FAILED")
    return 0 if not failures else 1


if __name__ == "__main__":
    sys.exit(main())

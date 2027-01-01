#!/usr/bin/env python3
"""ARCH §2.4's and §12.1's greps over the sources of every module: what the compiler and the link rules cannot hold.
src/eldennet/tests/dll_checks.py holds the rules of eldennet.dll's own sources and of the built file.

- The pure modules (en-proto, en-augur, en-core) read no clock, sleep nowhere, open no file, ask for no environment
  variable and draw no chance number of the system's: a replay gives the same answers bit for bit. A hash map is looked
  up and never walked there, for its order differs between standard libraries; a walk whose order can't matter says so
  in a comment with the words "any order" on its line or the one above.
- A game thread's token is made in en-gal's task.cpp alone (R1), beside en-proto, which declares it.
- A reinterpret_cast has a "SAFETY:" note, on its line or in the eight above it (R9), and stands in a module that may
  hold one: never in en-augur, en-prompt, en-overlay, eldennet or en-tools.
- In en-gal an address becomes a pointer in reader.cpp and the system layer (sys/) alone (R4), and a function to call in
  sys/register.cpp alone; no volatile and no Interlocked store, which could write past a copy (R2). What std::memcpy
  writes is then always a buffer of ours, for no other pointer into the game exists.
- en-overlay holds no lock (R6); en-gal's stand in Lodestar's files and the layout look's, whose answers another thread
  reads.
- en-gal, en-overlay and eldennet neither throw nor stop the program themselves (R3, R15).
- A function that Windows calls is noexcept and starts with ffi_guard (R3).
- No hook library is named anywhere (R12), nor the session's online switch (ARCH §5.5), nor what would write into this
  process's code or another's, but for the launcher's own injection and the one call of the trials' own writer (O268).
- Every source and test is built: a CMakeLists.txt names it, or a glob of one does. One that nothing names still passes
  whoever compiles it by hand, and no build runs it.

    source_rules.py --root <the repository>     the check
    source_rules.py --self-test                 each rule on a line that breaks it
"""
import argparse
import fnmatch
import os
import re
import sys

PURE = ("src/en-proto", "src/en-augur", "src/en-core")
NO_CASTS = ("src/en-augur", "src/en-prompt", "src/en-overlay", "src/eldennet", "src/en-tools")
NO_THROW = ("src/en-gal", "src/en-overlay", "src/eldennet")
MODULES = ("src", "devkit")
IMPURE = re.compile(r"\b(?:steady|system|high_resolution|utc|file)_clock\b|\bsleep_(?:for|until)\b|"
                    r"\bQueryPerformance\w+|"
                    r"\bGetTickCount\w*|\bstd::filesystem\b|<filesystem>|<fstream>|\bstd::[io]?fstream\b|\bfopen\b|"
                    r"\bgetenv\b|\brandom_device\b|\bstd::rand\b|\bstd::time\(|\btime\((?:nullptr|NULL|0)\)|"
                    r"\b(?:gm|local)time\w*\(")
LOCKS = re.compile(r"\bstd::(?:recursive_|shared_|timed_)?mutex\b|\bstd::condition_variable\w*|\bCRITICAL_SECTION\b|"
                   r"\bSRWLOCK\b")
GAL_LOCKS = re.compile(r"src/en-gal/(?:src|include/en/gal)/(?:lodestar\w*|layout_look)\.[ch]pp$")
THROWS = re.compile(r"\bthrow\b|\babort\(|\bstd::terminate\b|\bassert\(|\b__builtin_unreachable\b|\bstd::unreachable\b|"
                    r"\bstd::exit\b|\bExitProcess\b|\bTerminateProcess\(\s*GetCurrentProcess\b")
# alloc_count: operator new has no other way to refuse. block: a stack overflow leaves no stack to go on with (WHY§196).
MAY_THROW = {"src/eldennet/win/alloc_count.cpp", "src/eldennet/win/block.cpp"}
HOOKS = re.compile(r"\bMH_\w+|\bImGui_Impl\w*|\bDetour\w+|\bminhook\b|\bkiero\b|\bpolyhook\w*|\bsubhook\b|"
                   r"\bfunchook\b", re.I)
CODE_WRITES = re.compile(r"\b(?:WriteProcessMemory|VirtualProtect(?:Ex)?|VirtualAllocEx|CreateRemoteThread\w*|"
                         r"SetWindowsHookEx\w*|FlushInstructionCache)\b")
# inject: the launcher's own injection. trampoline: the page of our own that holds our task's table, made read-only.
MAY_WRITE = {"src/en-launcher/src/win/inject.cpp", "src/en-gal/src/sys/trampoline.cpp"}
# The ledger's hands (O268): the one file that writes into the game's memory, linked by files of their own alone, today
# the trials' (EN_TRIAL). It may call WriteProcessMemory on its own process, at one place, and nothing else of the list
# (Engine's K959).
OWN_WRITER = "src/en-ledger/win/hands.cpp"
OWN_WRITE = re.compile(r"\bWriteProcessMemory\(\s*GetCurrentProcess\(\),")
AS_POINTER = re.compile(r"reinterpret_cast<[^>()]*(?:\*|LPCWSTR|LPC?VOID)>\(\s*static_cast<(?:std::)?u?intptr_t>")
MAY_POINT = {"src/en-gal/src/reader.cpp"} | {"src/en-gal/src/sys/%s.cpp" % n for n in ("boot", "native_sys")}
AS_FUNCTION = re.compile(r"\b(?:reinterpret_cast|bit_cast)<\s*(?:\w*Fn\s*>|[^>]*\(\s*(?:\w+\s*)?\*\s*\)\s*\()")
STORES = re.compile(r"\bvolatile\b|\bInterlocked\w+|\b__movs[bwdq]\b|\b__stos[bwdq]\b")
ENTRY = re.compile(r"(?:\bWINAPI|\bCALLBACK)\s+(\w+)\s*\([^;{}]*?\)\s*(noexcept)?\s*\{\s*"
                   r"((?:return\s+|const\s+\w+\s+\w+\s*=\s*)?(?:\w+::)*ffi_guard\()?")
# en_dll_entry hands on to the C++ runtime (§1.7); the other two only end their own program.
MAY_ENTER = {("src/en-gal/src/sys/entry.cpp", "en_dll_entry"), ("src/en-launcher/src/dash/main.cpp", "now"),
             ("devkit/child/system.cpp", "crashed")}
NAMED = re.compile(r"(?:\$\{(?:CMAKE_CURRENT_SOURCE_DIR|PROJECT_SOURCE_DIR)\}/)?([\w.*${}/-]+\.cpp)\b")
HASHED = re.compile(r"\bstd::unordered_(?:multi)?(?:map|set)<.*>\s+(\w+)\s*(?:;|=|\{)")


def code_of(line):
    """A line without its comment and its literals' insides."""
    line = re.sub(r'"(?:[^"\\]|\\.)*"', '""', line)
    return line.split("//", 1)[0]


def without_blocks(text):
    return re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)


def read(root):
    out = {}
    for module in MODULES:
        for folder, folders, names in os.walk(os.path.join(root, module)):
            folders[:] = [f for f in folders if f not in ("tests", "third_party")]
            for n in names:
                if n.endswith((".cpp", ".hpp")):
                    path = os.path.join(folder, n)
                    with open(path, encoding="utf-8") as f:
                        out[os.path.relpath(path, root).replace(os.sep, "/")] = without_blocks(f.read()).split("\n")
    return out


def inside(path, modules):
    return any(path.startswith(m + "/") for m in modules)


def check(files):
    bad = []
    hashed = {}  # by module: a member may be declared in a header and walked in another file
    for path, lines in files.items():
        module = "/".join(path.split("/")[:2])
        if module in PURE:
            for line in lines:
                hashed.setdefault(module, set()).update(HASHED.findall(code_of(line)))
    for path, lines in files.items():
        module = "/".join(path.split("/")[:2])
        walked = hashed.get(module)
        walk = re.compile(r"\bfor\s*\([^;]*[^:]:\s*(?:\w+(?:\.|->))*(%s)\s*\)|\b(%s)\.c?begin\(" %
                          (("|".join(sorted(walked)),) * 2)) if walked else None
        whole = "\n".join(code_of(x) for x in lines)
        own_writes = 0
        for m in ENTRY.finditer(whole):
            # wWinMain is the program's own: what leaves it ends the program.
            if m.group(1) != "wWinMain" and (path, m.group(1)) not in MAY_ENTER and not (m.group(2) and m.group(3)):
                bad.append("%s:%d: an entry of the system's that is not noexcept or not guarded (R3): %s" %
                           (path, whole.count("\n", 0, m.start()) + 1, m.group(1)))
        for i, line in enumerate(lines):
            code = code_of(line)

            def found(what):
                bad.append("%s:%d: %s: %s" % (path, i + 1, what, line.strip()[:100]))

            if module in PURE and IMPURE.search(code):
                found("a clock, a file or chance in a pure module")
            if walk and walk.search(code) and not any("any order" in x for x in lines[max(0, i - 1):i + 1]):
                found("a hash map is walked in a pure module, with no word on its order")
            if "GameThread::issue" in code and path != "src/en-gal/src/task.cpp":
                found("a game thread's token made elsewhere (R1)")
            if "reinterpret_cast" in code:
                if inside(path, NO_CASTS):
                    found("a cast of an address in a module that holds none (ARCH §2.4)")
                elif not any("SAFETY:" in x for x in lines[max(0, i - 8):i + 1]):
                    found("a cast with no SAFETY: note (R9)")
            if inside(path, ("src/en-gal",)):
                if AS_POINTER.search(code) and path not in MAY_POINT:
                    found("an address of the game made a pointer outside the reader (R4)")
                if AS_FUNCTION.search(code) and path != "src/en-gal/src/sys/register.cpp":
                    found("an address made a function to call (R2)")
                if STORES.search(code):
                    found("a store past the compiler's back (R2)")
            if LOCKS.search(code) and (inside(path, ("src/en-overlay",)) or
                                       (inside(path, ("src/en-gal",)) and not GAL_LOCKS.match(path))):
                found("a lock (R6)")
            if inside(path, NO_THROW) and path not in MAY_THROW and THROWS.search(code):
                found("throws or stops the program (R3, R15)")
            if HOOKS.search(code):
                found("a hook library's or a renderer backend's name (R12)")
            if "IsEnableOnlineMode" in line:
                found("the session's online switch (ARCH §5.5)")
            if path not in MAY_WRITE and CODE_WRITES.search(code):
                own = len(OWN_WRITE.findall(code)) if path == OWN_WRITER else 0
                own_writes += own
                if own != len(CODE_WRITES.findall(code)) or own_writes > 1:
                    found("writes into code or another process")
    return bad


def built(text, folder):
    """The sources that a CMakeLists.txt in `folder` names, as patterns from the repository's root: a path of its own, one
    from the root, a glob, and one whose name a loop fills in."""
    text = re.sub(r"(?m)^([^\"#]*)#.*$", r"\1", text)
    out = set()
    for call in re.split(r"\)\s*\n", text):
        deep = "GLOB_RECURSE" in call
        for m in NAMED.finditer(call):
            name = re.sub(r"\$\{\w+\}", "*", m.group(1))
            at = name if m.group(0).startswith("${PROJECT_SOURCE_DIR}") else "%s/%s" % (folder, name)
            out.add(at)
            if deep:
                out.add(at.rpartition("/")[0] + "/*/" + at.rpartition("/")[2])
    return out


def unbuilt(root):
    names, sources = set(), []
    for module in MODULES:
        for folder, folders, files in os.walk(os.path.join(root, module)):
            folders[:] = [f for f in folders if f != "third_party"]
            at = os.path.relpath(folder, root).replace(os.sep, "/")
            sources += ["%s/%s" % (at, n) for n in files if n.endswith(".cpp")]
            if "CMakeLists.txt" in files:
                with open(os.path.join(folder, "CMakeLists.txt"), encoding="utf-8") as f:
                    names |= built(f.read(), at)
    return ["%s: no CMakeLists.txt names it, so no build has it" % s for s in sorted(sources)
            if s not in names and not any("*" in n and fnmatch.fnmatchcase(s, n) for n in names)]


def self_test():
    """Each rule on a line that breaks it, and on one beside it that doesn't."""
    core, gal, overlay = "src/en-core/src/a.cpp", "src/en-gal/src/a.cpp", "src/en-overlay/src/a.cpp"
    breaks = [
        (core, "auto t = std::chrono::steady_clock::now();"), (core, "#include <fstream>"),
        ("src/en-proto/include/a.hpp", "std::random_device r;"), ("src/en-augur/src/a.cpp", "std::time(nullptr);"),
        (core, "std::unordered_map<int, int> seen_;\nfor (const auto& [k, v] : seen_) f(k);"),
        (core, "std::unordered_set<int> seen;\nauto it = seen.begin();"),
        (gal, "const auto gt = GameThread::issue();"), (gal, "auto* p = reinterpret_cast<char*>(q);"),
        ("src/en-tools/src/a.cpp", "// SAFETY: none\nauto* p = reinterpret_cast<char*>(q);"),
        (gal, "// SAFETY: far\n" + "\n" * 8 + "auto* p = reinterpret_cast<char*>(q);"),
        (gal, "// SAFETY: x\nauto* p = reinterpret_cast<const T*>(static_cast<std::uintptr_t>(at));"),
        (gal, "// SAFETY: x\nauto f = reinterpret_cast<GetterFn>(p);"), (gal, "auto f = std::bit_cast<StepFn>(at);"),
        ("src/en-gal/src/sys/trampoline.cpp", "// SAFETY: x\nauto f = reinterpret_cast<int (*)(int)>(p);"),
        (gal, "volatile int* p = q;"), (gal, "InterlockedExchange64(p, 1);"),
        (overlay, "std::mutex m;"), (gal, "mutable std::mutex m;"), (overlay, "throw 1;"), (gal, "std::abort();"),
        ("src/en-launcher/src/a.cpp", "MH_Initialize();"), ("devkit/src/a.cpp", "f(); // IsEnableOnlineMode"),
        ("src/en-llm/src/a.cpp", "VirtualProtect(p, 1, 2, &o);"),
        # The one writer: the call anywhere else, on another process, a second time, and any other name of the list.
        ("src/en-ledger/src/ledger.cpp", "WriteProcessMemory(GetCurrentProcess(), a, &v, n, &m);"),
        ("src/en-trial/win/dll.cpp", "WriteProcessMemory(GetCurrentProcess(), a, &v, n, &m);"),
        ("src/eldennet/win/a.cpp", "WriteProcessMemory(GetCurrentProcess(), a, &v, n, &m);"),
        (OWN_WRITER, "WriteProcessMemory(other, a, &v, n, &m);"), (OWN_WRITER, "VirtualProtect(p, 1, 2, &o);"),
        (OWN_WRITER, "WriteProcessMemory(GetCurrentProcess(), a, &v, n, &m);\n"
                     "WriteProcessMemory(GetCurrentProcess(), b, &v, n, &m);"),
        ("src/en-launcher/src/a.cpp", "LRESULT CALLBACK proc(HWND w,\n  UINT m) {\n  return ffi_guard(1);\n}"),
        ("src/en-launcher/src/a.cpp", "DWORD WINAPI run(void* p) noexcept {\n  go(p);\n}"),
    ]
    keeps = [
        (core, "// no steady_clock here\nconst char* s = \"std::time(nullptr)\";"),
        (core, "/* std::mutex\n<fstream> */"),
        (core, "std::unordered_map<int, int> seen_;\n// any order\nfor (const auto& [k, v] : seen_) f(k);\n"
               "std::erase_if(seen_, f); seen_.find(1); for (const auto& x : seen_of) g(x);"),
        ("src/en-gal/src/task.cpp", "const GameThread gt = GameThread::issue();"),
        (gal, "// SAFETY: bytes\nauto* p = reinterpret_cast<char*>(q);"),
        ("src/en-gal/src/lodestar_x.cpp", "std::mutex m;"),
        ("src/en-gal/src/reader.cpp", "// SAFETY: x\nreinterpret_cast<const void*>(static_cast<std::uintptr_t>(at));"),
        ("src/en-gal/src/sys/register.cpp", "// SAFETY: x\nauto f = reinterpret_cast<GetterFn>(p);"),
        (gal, "// SAFETY: x\nauto base = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(module));"),
        ("src/en-llm/src/a.cpp", "throw 1; std::mutex m; std::chrono::steady_clock::now();"),
        ("src/en-launcher/src/win/inject.cpp", "WriteProcessMemory(p, a, b, n, nullptr);"),
        (OWN_WRITER, "return WriteProcessMemory(GetCurrentProcess(), a, &v, n, &m) != 0;"),
        (gal, "the_throw(); rethrow_;"),
        ("src/en-launcher/src/a.cpp", "DWORD WINAPI run(void* p) noexcept {\n  return proto::ffi_guard(c, 1, f);\n}\n"
                                      "BOOL WINAPI declared(int);\nusing F = HRESULT(WINAPI*)(int);"),
    ]
    wrong = ["not found: %s" % text for path, text in breaks if len(check({path: text.split("\n")})) != 1]
    wrong += ["found: %s" % text for path, text in keeps if check({path: without_blocks(text).split("\n")})]
    names = built("add_library(a\n  ${CMAKE_CURRENT_SOURCE_DIR}/src/a.cpp  # not src/b.cpp\n  win/${kind}.cpp)\n"
                  "file(GLOB T ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_*.cpp)\n"
                  "file(GLOB_RECURSE D ${PROJECT_SOURCE_DIR}/src/m/deep/*.cpp)\n", "src/m")
    if names != {"src/m/src/a.cpp", "src/m/win/*.cpp", "src/m/tests/test_*.cpp", "src/m/deep/*.cpp",
                 "src/m/deep/*/*.cpp"}:
        wrong.append("a CMakeLists.txt was read as %s" % sorted(names))
    return wrong


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--root")
    p.add_argument("--self-test", action="store_true")
    a = p.parse_args()
    wrong = self_test()
    if a.root:
        files = read(a.root)
        if len(files) < 300:
            wrong.append("only %d sources were found" % len(files))
        wrong += check(files) + unbuilt(a.root)
    for w in wrong:
        print(w)
    print("source rules: %s" % ("%d findings" % len(wrong) if wrong else "all kept"))
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())

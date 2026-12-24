"""Edoxa in LLDB: terms as Edoxa writes them, and commands that follow clauses.

Compile with  edoxac -g prog.edoxa  and start  debug/edoxa-lldb prog, or load this
file in a running LLDB with  command script import <path>/edoxa_lldb.py

LLDB's own `next`, `finish` and `bt` follow the C stack. In compiled Edoxa the
rest of a clause runs inside the predicate that the clause has called (see
src/codegen/codegen.cpp), so these commands would go astray. The commands here
follow activations of clauses. An activation is known by the address of its
frame, which all functions made from the clause keep in the variable __frame.

The layout of terms is that of runtime/rt.h, which checks it when compiled.
"""
import bisect
import re
import struct

import lldb

# ---------------------------------------------------------------------------
# Terms

REF, INT, FLOAT, STR, STRUCT, CLOSURE, CHAN, LAM, APP, HANDLE = range(10)
OPS = {"-", "+", "*", "/", "=", "<", ">", "=<", ">=", "::", "^", "->", ";", ",",
       "++", "//", "mod", "rem", "\\=", "=>", "<="}
MAX_ITEMS, MAX_DEPTH, MAX_STRING = 40, 12, 400


class Bad(Exception):
    """Memory that does not hold what it should."""


class Memory:
    def __init__(self, process):
        self.process = process
        self.env = None  # the substitutions around the term being shown

    def read(self, address, n):
        error = lldb.SBError()
        data = self.process.ReadMemory(address, n, error) if address else None
        if error.Fail() or not data or len(data) != n:
            raise Bad()
        return data

    def words(self, address, n):
        return struct.unpack("<%dQ" % n, self.read(address, 8 * n)) if n else ()

    def string(self, address):
        error = lldb.SBError()
        s = self.process.ReadCStringFromMemory(address, MAX_STRING + 1, error) if address else None
        if s is None or error.Fail():
            raise Bad()
        return s


class Term:
    def __init__(self, mem, address):
        for _ in range(100000):
            (self.tag, self.arity, self.ctor, self.ncap, self.value, self.name) = struct.unpack(
                "<iiiiqQ", mem.read(address, 32))
            if not 0 <= self.tag <= HANDLE:
                raise Bad()
            if self.tag not in (REF, APP) or self.value == address:
                break
            address = self.value  # bound
        self.mem, self.address = mem, address

    # A structure: tag, arity, the number of its constructor (ctor here), its
    # level, then its arguments; one without arguments has its name at 24. See
    # runtime/rt.h
    def args(self):
        n = self.ncap if self.tag == CLOSURE else self.arity
        if not 0 <= n <= 100000:
            raise Bad()
        if not n:
            return ()
        if self.tag == STRUCT:
            return self.mem.words(self.address + 16, n)
        return self.mem.words(self.mem.words(self.address + 32, 1)[0], n)

    def functor(self):
        if self.tag != STRUCT:
            return None
        if self.ctor < 0:  # a constant of pi
            return self.mem.string(self.name)
        return self.mem.string(self.mem.words(ctor_names(self.mem) + 8 * self.ctor, 1)[0])


def ctor_names(mem):
    """The address of the runtime's table of constructor names (edoxaCtorName)."""
    target = mem.process.GetTarget()
    for found in target.FindSymbols("edoxaCtorName"):
        address = found.GetSymbol().GetStartAddress().GetLoadAddress(target)
        if address != lldb.LLDB_INVALID_ADDRESS:
            return address
    raise Bad()


def quote_string(s):
    cut = len(s) > MAX_STRING
    for a, b in (("\\", "\\\\"), ('"', '\\"'), ("\n", "\\n"), ("\t", "\\t"), ("\r", "\\r"), ("\0", "\\x00")):
        s = s.replace(a, b)
    return '"' + s[:MAX_STRING] + ('"...' if cut else '"')


def quote_name(n):
    if re.fullmatch(r"[a-z][A-Za-z0-9_]*|nil|\{\}|[-+*/\\^<>=~:.?@#&$]+", n):
        return n
    return "'" + n.replace("'", "\\'") + "'"


def show(mem, address, depth=0):
    if depth > MAX_DEPTH:
        return "..."
    t = Term(mem, address)
    sub = lambda a: show(mem, a, depth + 1)
    if t.tag == REF:
        return "_%d" % struct.unpack("<Q", mem.read(t.address + 8, 8))[0]
    if t.tag == INT:
        return str(t.value)
    if t.tag == FLOAT:
        s = "%.15g" % struct.unpack("<d", mem.read(t.address + 16, 8))[0]
        return s if re.search(r"[.eEn]", s) else s + ".0"
    if t.tag == STR:  # a cell of 16 bytes: the length in arity, the bytes at offset 8
        # (a string of 2^31 bytes or more: arity -1, the length in value); a
        # slice has no zero byte at its end
        size = t.arity if t.arity >= 0 else t.value
        data_at = struct.unpack("<Q", mem.read(t.address + 8, 8))[0]
        if not 0 <= size <= 1 << 40:
            raise Bad()
        data = mem.read(data_at, min(size, MAX_STRING + 1)) if size else b""
        return quote_string(data.decode("utf-8", "replace"))
    if t.tag == CHAN:
        return "<<channel %d>>" % t.value
    if t.tag == HANDLE:
        return "<<%s %d>>" % (("process", "socket", "listener")[t.ctor], t.value)
    if t.tag == CLOSURE:
        name = predicate_at(mem.process.GetTarget(), mem.words(t.address + 40, 1)[0])
        captured = "".join(" " + show_arg(mem, a, depth + 1) for a in t.args())
        return "<<%s%s>>" % (name or "closure", captured)
    if t.tag == LAM:
        *params, body = mem.words(mem.words(t.address + 32, 1)[0], t.arity + 1)
        return "".join(sub(p) + "\\ " for p in params) + sub(body)
    if t.tag == APP and t.arity <= 0:  # a pending substitution: the term name, with an Env
        before = mem.env
        mem.env = (mem.words(t.address + 8, 1)[0], before)
        try:
            return show(mem, t.name, depth)
        finally:
            mem.env = before
    if t.tag == APP:
        return " ".join(show_arg(mem, a, depth + 1) for a in t.args())
    if t.ctor == -1 and not t.arity and mem.env:
        return show_constant(mem, t, depth)
    name, args = t.functor(), t.args()
    if name == "::" and len(args) == 2:
        items = []
        while True:
            if len(items) == MAX_ITEMS:
                return "[" + ", ".join(items) + ", ...]"
            items.append(sub(args[0]))
            t = Term(mem, args[1])
            args = t.args() if t.functor() == "::" and t.arity == 2 else None
            if args is None:
                break
        tail = "" if t.functor() == "nil" and not t.arity else " | " + show(mem, t.address, depth + 1)
        if tail.startswith(" | ["):  # a pending substitution in the tail
            tail = ", " + tail[4:-1]
        return "[" + ", ".join(items) + tail + "]"
    if name == "$map":
        items = []

        def entries(node):
            args = Term(mem, node).args()
            if args and len(items) <= MAX_ITEMS:
                entries(args[3])
                items.append("pr %s %s" % (show_arg(mem, args[1], depth + 1), show_arg(mem, args[2], depth + 1)))
                entries(args[4])

        entries(t.address)
        return "map [" + ", ".join(items[:MAX_ITEMS]) + (", ...]" if len(items) > MAX_ITEMS else "]")
    if name == "$sarray":  # an array of at most 32 elements, in one cell
        items = [sub(a) for a in args[:MAX_ITEMS]]
        return "array [" + ", ".join(items) + (", ...]" if len(args) > len(items) else "]")
    if name == "$array" and len(args) == 3:
        items, size = [], Term(mem, args[0]).value

        def elements(node, shift):
            for a in Term(mem, node).args():
                if len(items) >= MAX_ITEMS:
                    return
                if shift:
                    elements(a, shift - 5)
                else:
                    items.append(sub(a))

        elements(args[2], Term(mem, args[1]).value)
        return "array [" + ", ".join(items) + (", ...]" if size > len(items) else "]")
    if not args:
        return quote_name(name)
    if len(args) == 2 and name in OPS:
        return "%s %s %s" % (show_arg(mem, args[0], depth + 1), name, show_arg(mem, args[1], depth + 1))
    return quote_name(name) + "".join(" " + show_arg(mem, a, depth + 1) for a in args)


def show_constant(mem, t, depth):
    """A constant of pi: what the substitutions put in its place, from the inside out."""
    before = env = mem.env
    while env:
        binding, env = env
        for _ in range(100000):
            if not binding:
                break
            constant, value, binding = mem.words(binding, 3)
            if constant == t.address:
                mem.env = env
                try:
                    return show(mem, value, depth)
                finally:
                    mem.env = before
    return quote_name(t.functor())


def show_arg(mem, address, depth=0):
    s = show(mem, address, depth)
    simple = s[0] in '"[' or s.startswith("<<") or not re.search(r"[ \\]", s)
    return s if simple and not s.startswith("-") else "(" + s + ")"


def term_summary(value, _dict):
    try:
        return show(Memory(value.GetProcess()), value.GetValueAsUnsigned())
    except Bad:
        return "<not a term>"


# ---------------------------------------------------------------------------
# Functions that come from clauses. Symbols: edoxa.<module>.<name>/<n>#<mode>.<part>
# where the part is clause<i> for the beginning of a clause

SYMBOL = re.compile(r"^edoxa\.(.*?)\.([^.]*/\d+)#(\d+)(?:\.(.*))?$|^edoxa\.(.*)$")


def symbol(function):
    return function.GetMangledName() or function.GetName() or ""


def predicate_at(target, address):
    s = target.ResolveLoadAddress(address).GetSymbol()
    m = SYMBOL.match((s.GetMangledName() or s.GetName() or "") if s.IsValid() else "")
    return m.group(2) if m and m.group(2) else None


def is_library(function):
    d = function.GetStartAddress().GetLineEntry().GetFileSpec().GetDirectory() or ""
    return d.endswith("/edoxac/lib") or d.endswith("/share/edoxa/lib")


def predicate(function):
    m = SYMBOL.match(symbol(function))
    return m.group(2) if m and m.group(2) else function.GetName()


def procedure(function):
    return symbol(function).split("#")[0]


def is_clause(function):
    return re.search(r"#\d+\.clause\d+$", symbol(function)) is not None


class Activation:
    """What a C frame belongs to: an activation of a clause of the program."""

    def __init__(self, frame):
        self.c, self.function = frame, frame.GetFunction()
        self.frame = frame.FindVariable("__frame").GetValueAsUnsigned()
        e = frame.GetLineEntry()
        self.line, self.file = e.GetLine(), e.GetFileSpec()

    def name(self):
        return predicate(self.function)

    def place(self):
        return "%s:%d" % (self.file.GetFilename(), self.line)


def from_clause(frame):
    f = frame.GetFunction()
    return f.IsValid() and symbol(f).startswith("edoxa.") and frame.FindVariable("__frame").IsValid()


def activations(thread):
    """The clause that is being proved, the one that called it, and so on. C
    frames of predicates that have succeeded but may have more solutions lie
    between them, and are skipped."""
    out, skip = [], None
    for c in thread:
        if not from_clause(c):
            continue
        a = Activation(c)
        if skip is None:
            out.append(a)
            skip = a.frame
        if a.frame == skip and is_clause(a.function):
            skip = None  # the next C frames are those of its caller
    return out


# ---------------------------------------------------------------------------
# Stepping

LINES = {}
STEPPING = False


def line_table(target, cu):
    """The line entries of the program, by address"""
    key = ("table", target.GetProcess().GetUniqueID())
    if key not in LINES:
        out = []
        for i in range(cu.GetNumLineEntries()):
            e = cu.GetLineEntryAtIndex(i)
            if e.GetLine():
                out.append((e.GetStartAddress().GetLoadAddress(target), e.GetLine()))
        LINES[key] = sorted(out)
    return LINES[key]


def line_starts(target, function):
    """Addresses in the function where a line begins; first the one where a
    breakpoint on the function stops"""
    key = (target.GetProcess().GetUniqueID(), symbol(function))
    if key not in LINES:
        start = function.GetStartAddress().GetLoadAddress(target)
        body = start + function.GetPrologueByteSize()
        end = function.GetEndAddress().GetLoadAddress(target)
        table = line_table(target, function.GetStartAddress().GetCompileUnit())
        out, last = [body], None
        for a, line in table[bisect.bisect_left(table, (start, 0)):bisect.bisect_left(table, (end, 0))]:
            if a > body and line != last:
                out.append(a)
            last = line
        LINES[key] = out
    return LINES[key]


def functions(target):
    """The functions made from clauses"""
    key = ("functions", target.GetProcess().GetUniqueID())
    if key not in LINES:
        module = target.GetModuleAtIndex(0)
        found = []
        for s in module:
            if (s.GetMangledName() or s.GetName() or "").startswith("edoxa."):
                f = s.GetStartAddress().GetFunction()
                if f.IsValid():
                    found.append(f)
        LINES[key] = found
    return LINES[key]


def stopped_thread(process):
    """The thread that stopped the program, or the selected one"""
    for t in process:
        if t.GetStopReason() not in (lldb.eStopReasonNone, lldb.eStopReasonInvalid):
            return t
    return process.GetSelectedThread()


def position(thread):
    c = thread.GetFrameAtIndex(0)
    return c.GetPC(), c.GetSP()


def step(debugger, result, into, out, library):
    target = debugger.GetSelectedTarget()
    process = target.GetProcess()
    stack = activations(process.GetSelectedThread())
    if not stack:
        result.SetError("the program is not in a clause that was compiled with -g")
        return
    here, live = stack[0], {a.frame for a in stack}
    start_line = here.line
    library = library or is_library(here.function)
    was = process_of(process.GetSelectedThread())
    if out:
        live.discard(here.frame)
    if not library:
        live -= {a.frame for a in stack if is_library(a.function)}

    procedures = {procedure(a.function) for a in stack if a.frame in live}
    addresses, entries = set(), set()
    for f in functions(target):
        if procedure(f) in procedures or into and (library or not is_library(f)):
            starts = line_starts(target, f)
            addresses.update(starts)
            if is_clause(f):
                entries.add(starts[0])
    points = {}
    for a in addresses | entries:
        b = target.BreakpointCreateByAddress(a)
        points[b.GetID()] = b

    global STEPPING
    STEPPING = True
    asynchronous, found = debugger.GetAsync(), None
    debugger.SetAsync(False)
    try:
        while True:
            before = {t.GetThreadID(): position(t) for t in process}
            process.Continue()
            if process.GetState() != lldb.eStateStopped:
                break
            found = None
            for thread in process:
                reason = thread.GetStopReason()
                ids = {thread.GetStopReasonDataAtIndex(i)
                       for i in range(0, thread.GetStopReasonDataCount(), 2)}
                if reason == lldb.eStopReasonBreakpoint and ids - set(points) or \
                        reason in (lldb.eStopReasonSignal, lldb.eStopReasonException):
                    found = thread  # a breakpoint of the user, an error, a crash
                    break
                # Several workers may stop at once, and only one may say why
                c = thread.GetFrameAtIndex(0)
                pc = c.GetPC()
                if pc not in addresses or reason != lldb.eStopReasonBreakpoint and \
                        before.get(thread.GetThreadID()) == position(thread):
                    continue  # elsewhere, or it has not moved since the last stop
                a = Activation(c)
                if pc in entries:
                    live.discard(a.frame)  # that activation has ended; its memory is used again
                    stop = into
                else:
                    stop = (into or a.frame in live) and (a.frame != here.frame or a.line != start_line)
                    if a.frame == here.frame:
                        start_line = 0  # when it comes back to this line, that counts
                if stop and not found:
                    found = thread
            if found:
                break
    finally:
        STEPPING = False
        for i in points:
            target.BreakpointDelete(i)
        debugger.SetAsync(asynchronous)
    report(process, result, was, found)


def report(process, result, was=None, thread=None):
    if process.GetState() == lldb.eStateExited:
        result.AppendMessage("the program has ended with exit status %d" % process.GetExitStatus())
        return
    thread = thread or stopped_thread(process)
    process.SetSelectedThread(thread)
    for c in thread:  # the runtime may have stopped: show the clause
        if from_clause(c):
            thread.SetSelectedFrame(c.GetFrameID())
            a = Activation(c)
            now = process_of(thread)
            other = "" if now == was else " in " + now if now else ""
            result.AppendMessage("%s at %s%s" % (a.name(), a.place(), other))
            path = a.file.fullpath
            try:
                with open(path, encoding="utf-8") as f:
                    result.AppendMessage("-> %-4d %s" % (a.line, f.read().split("\n")[a.line - 1]))
            except (OSError, IndexError):
                pass
            return
    result.AppendMessage("stopped: " + thread.GetStopDescription(200))


# ---------------------------------------------------------------------------
# Processes

def number(value, *path):
    for p in path:
        value = value.GetChildMemberWithName(p)
    value = value.GetNonSyntheticValue()
    while value.GetNumChildren() and not value.GetType().IsPointerType():  # std::atomic, perhaps with a base
        value = value.GetChildAtIndex(0)
    return value.GetValueAsUnsigned()


def runtime_variable(target, name):
    v = target.FindFirstGlobalVariable(name)
    if not v.IsValid():
        raise Bad()
    return v


def parked_at(target, mem, sp):
    """The clause in which a process waits: its saved registers are on its stack"""
    triple = target.GetTriple()
    if triple.startswith(("arm64", "aarch64")):
        fp, pc = mem.words(sp, 2)
    else:
        fp, pc = mem.words(sp + 48, 2)  # see edoxa_switch in runtime/context.cpp
    for _ in range(200):
        a = target.ResolveLoadAddress(pc - 1)
        f = a.GetFunction()
        if f.IsValid() and symbol(f).startswith("edoxa.") and not is_library(f):
            e = a.GetLineEntry()
            return "%s at %s:%d" % (predicate(f), e.GetFileSpec().GetFilename(), e.GetLine())
        if not fp:
            break
        fp, pc = mem.words(fp, 2)
    return None


def waits_for(target, mem, p):
    offers, n = p.GetChildMemberWithName("offers"), number(p, "numOffers")
    what = []
    for i in range(n if offers.GetValueAsUnsigned() else 0):
        o = offers.GetChildAtIndex(i, lldb.eNoDynamicValues, True)
        kind = number(o, "kind")
        if kind == 0:
            what.append("receive")
        elif kind == 1:
            what.append("send " + show(mem, number(o, "msg")))
        elif kind == 3:
            what.append("the end of a timeout")
    if what:
        return "waits to " + " or ".join(what) if what[0] != "the end of a timeout" else "waits for " + " or ".join(what)
    if number(p, "joining"):
        return "waits for a branch of P | Q"
    return "waits for the clock or the network"


def all_processes(target):
    p = runtime_variable(target, "Procs")
    for _ in range(10000):
        if not p.GetValueAsUnsigned():
            return
        yield p
        p = p.GetChildMemberWithName("next")


def process_name(p):
    return "main" if number(p, "mainProc") else "process %d" % number(p, "id")


def runs_on(thread, p):
    """A process runs when a thread uses its stack"""
    return number(p, "stack", "lo") <= thread.GetFrameAtIndex(0).GetSP() < number(p, "stack", "hi")


def process_of(thread):
    try:
        for p in all_processes(thread.GetProcess().GetTarget()):
            if runs_on(thread, p):
                return process_name(p)
    except Bad:
        pass
    return None


def processes(debugger, result):
    target = debugger.GetSelectedTarget()
    process = target.GetProcess()
    mem = Memory(process)
    selected = process.GetSelectedThread().GetThreadID()
    rows = []
    for p in all_processes(target):
        thread = next((t for t in process if runs_on(t, p)), None)
        where = None
        if thread:
            state = "runs"
            stack = activations(thread)
            stack = [a for a in stack if not is_library(a.function)] or stack
            where = "%s at %s" % (stack[0].name(), stack[0].place()) if stack else None
        else:
            state = waits_for(target, mem, p) if number(p, "state") == 1 else "is ready"
            try:
                where = parked_at(target, mem, number(p, "sp"))
            except Bad:
                pass
        mark = "*" if thread and thread.GetThreadID() == selected else " "
        rows.append((number(p, "id"), "%s %s %s%s" % (mark, process_name(p), state, ", in " + where if where else "")))
        if len(rows) == 1000:
            result.AppendMessage("the newest 1000 processes:")
            break
    for _, row in sorted(rows):
        result.AppendMessage(row)


# ---------------------------------------------------------------------------
# The command

HELP = """edoxa <command>: for programs compiled with edoxac -g

  edoxa step [-a]     go on to the next goal, of whatever clause or process. Goals
                     of the library count only with -a
  edoxa next          go on to the next goal of this clause, or of its caller
  edoxa finish        go on until this clause is done
  edoxa where         the clauses being proved, from the innermost outwards
  edoxa vars          the variables of this clause
  edoxa processes     the processes, and what they wait for
  edoxa errors        stop when the program makes an error

After a failure the program goes back to an earlier choice. If that is in a
clause that is still being proved, next and finish stop there.

Useful commands of LLDB: run, continue, b path/3 (a predicate), b file.edoxa:12
(a line), p X or frame variable X (a variable), up, down, quit."""


def where(thread, result):
    stack = activations(thread)
    for i, a in enumerate(stack):
        result.AppendMessage("%s #%-3d %s at %s" % (">" if i == 0 else " ", i, a.name(), a.place()))
    if not stack:
        result.AppendMessage("not in a clause that was compiled with -g")


def variables(thread, result):
    c = thread.GetSelectedFrame()
    if not from_clause(c):
        stack = activations(thread)
        if not stack:
            result.SetError("not in a clause that was compiled with -g")
            return
        c = stack[0].c
    for v in c.GetVariables(True, True, False, True):
        if v.GetName() != "__frame":
            result.AppendMessage("%s : %s = %s" % (v.GetName(), v.GetTypeName().replace(" (Edoxa)", ""),
                                                    term_summary(v, None)))


def edoxa(debugger, line, result, _dict):
    words = line.split()
    command = words[0] if words else "help"
    if command in ("help", "-h", "--help"):
        result.AppendMessage(HELP)
        return
    process = debugger.GetSelectedTarget().GetProcess()
    if command == "errors":
        errors(debugger, result)
        return
    if not process.IsValid() or process.GetState() != lldb.eStateStopped:
        result.SetError("the program is not stopped at a breakpoint; use b and run first")
        return
    thread = process.GetSelectedThread()
    try:
        if command == "step":
            step(debugger, result, True, False, "-a" in words)
        elif command == "next":
            step(debugger, result, False, False, False)
        elif command == "finish":
            step(debugger, result, False, True, False)
        elif command == "where":
            where(thread, result)
        elif command == "vars":
            variables(thread, result)
        elif command == "processes":
            processes(debugger, result)
        else:
            result.SetError("unknown command: edoxa %s (see edoxa help)" % command)
    except Bad:
        result.SetError("the memory of the program does not have the expected layout: "
                        "are edoxac, its runtime and this script of the same version?")


def errors(debugger, result):
    target = debugger.GetSelectedTarget()
    for name in ("edoxa_fatal", "dieWith"):
        b = target.BreakpointCreateByName(name)
        b.SetScriptCallbackFunction(__name__ + ".at_error")
        b.AddName("edoxa_errors")
    if result:
        result.AppendMessage("the program will stop when it makes an error")


def at_error(frame, _location, _dict):
    if frame.GetThread().GetFrameAtIndex(1).GetFunctionName() and \
            "edoxa_fatal" in frame.GetThread().GetFrameAtIndex(1).GetFunctionName():
        return False  # dieWith from edoxa_fatal: the same error
    message = frame.FindVariable("msg").GetSummary()
    print("Edoxa error: %s" % (message or "").strip('"'))
    stack = activations(frame.GetThread())
    if stack and not STEPPING:  # else the command reports where
        print("in %s at %s" % (stack[0].name(), stack[0].place()))
        frame.GetThread().SetSelectedFrame(stack[0].c.GetFrameID())
    return True


def set_breakpoint(debugger, line, result, _dict):
    """b path/3: on every clause of a predicate; b file.edoxa:12 and the rest as in LLDB"""
    # LLDB 22 on Linux does not find a function of this name without a pattern
    place = line.strip()
    if re.fullmatch(r"[^\s:]+/\d+", place):
        command = 'breakpoint set -r "^%s$"' % re.sub(r"([^\w/])", r"\\\1", place)
    else:
        command = "_regexp-break " + place
    out = lldb.SBCommandReturnObject()
    debugger.GetCommandInterpreter().HandleCommand(command, out)
    if out.Succeeded():
        result.AppendMessage((out.GetOutput() or "").rstrip())
    else:
        result.SetError((out.GetError() or "").rstrip().replace("error: ", "", 1))


def __lldb_init_module(debugger, _dict):
    run = debugger.HandleCommand
    run("command unalias b")
    run("command script add -f %s.set_breakpoint b" % __name__)
    run('type summary add -w edoxa -F %s.term_summary "edoxaTerm *"' % __name__)
    run("type category enable edoxa")
    # so that the output of the program appears when it is written
    run("settings set target.env-vars EDOXA_LINE_BUFFERED=1")
    run("command script add -o -h 'Follow a Edoxa program: step, next, finish, where, vars, processes, errors' "
        "-f %s.edoxa edoxa" % __name__)

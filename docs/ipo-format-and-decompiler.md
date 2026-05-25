# INPA Qt Runtime — User Guide

`INPAQtRuntime.exe` is a Qt-based runtime for BMW INPA compiled diagnostic
scripts (`.IPO` files). It contains two cooperating parts:

1. **An initial Qt GUI interpreter** — loads an `.IPO`, executes its bytecode
   on a stack-machine VM, and renders the INPA screens, menus, and value
   displays as a Qt UI.
2. **A built-in decompiler** — reverse-engineers `.IPO` files back into
   readable source at three levels of detail (raw assembly, named pseudo-source,
   or reconstructed `.IPS`-like source).

## Usage

GUI runtime (default — no arguments needed beyond the file picker):

```
INPAQtRuntime.exe
```

Decompiler:

```
INPAQtRuntime.exe --dump <file.ipo> [--decompile | --source]
```

---

## Qt GUI Interpreter

The GUI side executes `.IPO` bytecode and presents the result as an interactive
Qt application. The architecture splits cleanly into VM, scheduler, UI state,
and Qt widgets so the same VM can drive headless tests or a real window.

### Components

| Component                  | File                                                                            | Role                                                                                              |
|----------------------------|---------------------------------------------------------------------------------|---------------------------------------------------------------------------------------------------|
| `VM`                       | [src/vm.cpp](../src/vm.cpp) (~2,260 lines)                                      | Stack-machine bytecode interpreter — executes all 17 opcodes, dispatches the 158 system functions |
| `ExecutionContext`         | [src/execution_context.cpp](../src/execution_context.cpp)                       | Per-frame operand stack, locals, call stack                                                       |
| `ScreenExecutor`           | [src/screen_executor.cpp](../src/screen_executor.cpp)                           | Runs screen init + cyclic LINE/control update functions                                           |
| `MainScheduler`            | [src/main_scheduler.cpp](../src/main_scheduler.cpp)                             | Drives the cyclic refresh loop and dispatches menu / state-machine events                         |
| `UIProvider`               | [src/ui_provider.cpp](../src/ui_provider.cpp)                                   | Abstract UI surface — 80×30 cell grid, menus, analog/digital value lists, signals for repaint     |
| `InpaWidget`               | [src/inpa_widget.cpp](../src/inpa_widget.cpp)                                   | Qt widget that renders the `UIProvider` state                                                     |
| `ScreenWidget`             | [src/screen_widget.cpp](../src/screen_widget.cpp)                               | Inner cell-grid painter                                                                           |
| `MainWindow`               | [src/mainwindow.cpp](../src/mainwindow.cpp)                                     | `QMainWindow` shell — file open, start/stop, keyboard input forwarding                            |

### What the interpreter currently supports

- **Bytecode execution.** All VM opcodes (`LOAD`, `PUSHIMM`, `ALU`, `JMP`,
  `JMPNZ`, `CALL`, `CALLE`, `FRAME`, `RET`, `ALLOC`, `MOVE`, …) and the full
  scope model (global / local / const / screen / menu / state machine).
- **System functions.** The 158-entry INPA system function table is dispatched
  from `VM::executeCall`. Includes menu/navigation, screen control, type
  conversion, UI output, user input, EDIABAS/ECU stubs, file I/O, structure ops.
- **Screens.** Init function runs once; LINE blocks and controls execute
  cyclically driven by `MainScheduler`. Output flows through `UIProvider`
  (text/analog/digital/ftext) into an 80×30 cell buffer.
- **Menus.** Items rendered with enable/repeat flags; keyboard selection
  dispatches the per-item handler back into the VM.
- **State machines.** State handlers run via `setstate`; nested calls
  supported via `callStateMachine`/`returnStateMachine`.
- **Pagination.** Long screens scroll via `setTotalLines`/`scrollLines` so
  17,000-line MSD80 displays remain navigable.
- **External DLL stubs.** `CALLE` parses the `dllname::Function:type:params`
  binding from the constant pool — actual DLL dispatch is stubbed pending
  EDIABAS integration.

### What's "initial" about it

- EDIABAS / ECU communication (`INPAapiInit`, `INPAapiJob`,
  `INPAapiResultAnalog`, etc.) currently returns placeholder data — wiring
  to a real EDIABAS backend is the next step.
- Some less-common system functions (DTM logging, PEM printing, structure
  ops past the basics) are stubbed.
- The widget layer is functional but minimal — fonts/colors/sizing match
  INPA's 80×30 character grid but aren't yet pixel-equivalent to the original
  Win32 INPA UI.

---

## Decompiler

The decompiler reads an `.IPO` and prints reconstructed source. It does not
require the GUI and is selected with `--dump`.

### Modes

| Flag                  | Mode          | Output                                     | Typical size (MSD80) |
|-----------------------|---------------|--------------------------------------------|----------------------|
| `--dump`              | Raw assembly  | Mnemonics + hex operands                   | ~67,900 lines        |
| `--dump --decompile`  | Pseudo-source | Named instructions with addresses          | ~67,900 lines        |
| `--dump --source`     | Source-level  | Reconstructed INPA `.IPS`-like code        | ~17,500 lines        |

#### `--dump` — Raw assembly

One line per VM instruction with the opcode mnemonic and raw hex operands.
Useful for low-level inspection of the bytecode stream.

### `--dump --decompile` — Pseudo-source

Same one-line-per-instruction layout, but operands are resolved to names
(globals, constants, system functions, jump labels) and printed with their
addresses. Useful for tracing control flow.

### `--dump --source` — Source-level

Recognizes multi-instruction patterns and reconstructs structured source:

- **Function calls**: `FRAME` + arg pushes + `CALL` → `functionName(arg1, arg2, ...);`
- **Assignments**: `LOAD` + `PUSHR` + `MOVE` → `target = value;`
- **Expressions**: chained `LOAD` + `ALU` sequences → `a + b`, `x == y`, `!flag`, etc.
- **If / if-else**: forward `JMPNZ` with matching tail `JMP` → `if (cond) { ... } else { ... }`
- **While loops**: forward `JMPNZ` with a back-edge `JMP` → `while (cond) { ... }`
- **Return**: `RET` → `return;`
- **Global declarations**: emitted at the top of the file with their declared types.
- **Function parameters**: parameter counts are inferred by scanning call sites
  for each user function, and the first N locals are named `p_00`, `p_01`, ….

Goto/label emission is a **fallback** for branches the structural analyzer
can't fit into an `if`/`while` (e.g. overlapping ranges, non-reducible flow).
Most decompiled code uses structured constructs.

### Example output

Source-level output for one LINE block of the MSD80 status screen:

```c
SCREEN s_status_analog()
{
    LINE("Headrest", "")
    {
        text(0x0000, 0x0001, "Headrest [Volt]: ");
        INPAapiResultAnalog(l_00, "STAT_HEADREST_VALUE", 0x0001);
        analogout(l_00, 0x0001, 0x001E, 0, 5, 0, 5, "");
    }
}
```

And a reconstructed if-else from arbitrary user code:

```c
if (g_0B == true)
{
    setscreen(s_main, true);
}
else
{
    setscreen(s_error, true);
}
```

### What's reconstructed vs. what isn't

**Reconstructed:**
- Structured `if`, `if/else`, and `while` blocks from branch analysis.
- Expression trees with operator precedence flattened (`a + b * c` is emitted
  in the order the VM computes it, with parentheses from ALU grouping).
- System function names (158 entries) and user function names from block
  headers.
- External DLL imports decoded from the `dllname::Function:type:params`
  constant-pool entries.
- Screen, menu, and state-machine identifiers resolved to their declared names.

**Not reconstructed:**
- **Source-level variable names.** The IPO format does not preserve them.
  Globals appear as `g_XX`, locals as `l_XX`, and inferred parameters as
  `p_XX`.
- **Integer literal radix.** Integers, longs, and bytes are emitted in hex
  (`0x0005` rather than `5`), matching the raw bytecode encoding. Reals use
  the shortest `%g` form.
- **`for` loops, `switch`, `do/while`.** The INPA compiler lowers these into
  `while` + branches; the analyzer recovers them only as `while` or as
  if-chains.
- **Unusual flow shapes** that don't fit a single-entry/single-exit structured
  block fall back to `goto L_XXXX;` with explicit labels.

### Implementation

- [include/ipo_dumper.h](../include/ipo_dumper.h) / [src/ipo_dumper.cpp](../src/ipo_dumper.cpp) — all three dump modes (~1,750 lines)
- [include/ipo_parser.h](../include/ipo_parser.h) / [src/ipo_parser.cpp](../src/ipo_parser.cpp) — binary parser (~490 lines)
- [include/ipo_types.h](../include/ipo_types.h) / [src/ipo_types.cpp](../src/ipo_types.cpp) — type definitions, opcode and system-function tables (~260 lines)

---

## Credits

This is a C++ implementation of an IPO decompiler. The IPO file format was
originally documented and reverse-engineered by the
[emdzej/inpax](https://github.com/emdzej/inpax) project (TypeScript). For
details on the file format, opcode set, and system-function table, refer to
that project's documentation.

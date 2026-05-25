# INPA Qt Runtime - Implementation Status Report

Generated: 2026-05-24

## Summary

The Qt INPA runtime is a functional IPO bytecode interpreter and GUI that can load, decompile, and execute INPA diagnostic scripts. This report documents what works, what's been implemented, and what remains as stubs.

The project ships **two cooperating components** from a single binary:

1. **Qt GUI interpreter** — loads an `.IPO`, runs its bytecode on a stack-machine VM, renders screens/menus through Qt.
2. **Decompiler** — `--dump` mode reverse-engineers `.IPO` back to source (see [docs/ipo-format-and-decompiler.md](docs/ipo-format-and-decompiler.md)).

The decompiler and parser are Qt-free (`ipo_types`, `ipo_parser`, `ipo_dumper`); the VM and UI layers depend on Qt.

---

## Architecture Overview

```
main.cpp
 ├── --dump path (no Qt)
 │     └── IpoParser → IpoDumper (raw / decompile / source modes)
 │
 └── GUI path
       └── MainWindow (QMainWindow)
             └── InpaWidget (central widget)
                   ├── UIProvider (abstract UI state — 80×30 cell grid)
                   ├── VM (bytecode interpreter)
                   │     ├── calls UIProvider methods for output
                   │     └── system-function overrides for setscreen / setmenu
                   └── MainScheduler
                         ├── ScreenExecutor (cyclic screen updates)
                         └── F-key → menu item dispatch
```

---

## Decompiler

| Feature | Status | Notes |
|---------|--------|-------|
| `--dump` raw assembly | ✅ | One line per instruction, hex operands |
| `--dump --decompile` named pseudo-source | ✅ | Resolved names, addresses, jump labels |
| `--dump --source` reconstructed `.IPS` | ✅ | Pattern-collapsed source-level output |
| Structured `if` / `if-else` recovery | ✅ | Forward `JMPNZ` + tail `JMP` analysis |
| Structured `while` recovery | ✅ | Forward `JMPNZ` + back-edge `JMP` analysis |
| Expression trees from ALU sequences | ✅ | Binary + unary, all 18 ALU ops |
| Function-parameter inference | ✅ | Arg count scanned from call sites → `p_00`, `p_01`, … |
| Global declarations with types | ✅ | Emitted at top of source output |
| System function names (158) | ✅ | Full table resolution |
| External DLL imports (CALLE) | ✅ | Decoded from `dllname::Function:type:params` constants |
| Source-level variable names | ❌ | Not preserved in IPO format — synthetic `g_XX` / `l_XX` |
| `for` / `switch` / `do-while` recovery | ❌ | Lowered to `while` + branches in bytecode |
| Goto/label fallback | ✅ | For non-reducible flow that doesn't fit `if`/`while` |

---

## ✅ Fully Implemented

### IPO Parser
| Feature | Status | Notes |
|---------|--------|-------|
| v1.x format | ✅ | Legacy support |
| v5.x format | ✅ | Modern format |
| All block types | ✅ | Functions, screens, menus, state machines, globals, constants |
| Logic tables | ⚠️ | Parsed but data blocks skipped |

### Bytecode VM
| Feature | Status | Notes |
|---------|--------|-------|
| All 17 opcodes | ✅ | LOAD, PUSHREF, LOADINOUTREF, MOVE, PUSHR, PUSHREFSTORE, ALLOC, ALU, JMP, JMPNZ, CALL, CALLE, RET, FRAME, LOGTABLE, PUSHIMM, EXIT |
| All 18 ALU ops | ✅ | ADD, SUB, MUL, DIV, MOD, AND, OR, XOR, EQ, NE, LT, LE, GT, GE, NEG, NOT, SHL, SHR |
| CALL/RET | ✅ | Proper frame handling, condition reset |
| Sign-extension | ✅ | PUSHIMM int/long correctly sign-extend |

### GUI / Screen System
| Feature | Status | Notes |
|---------|--------|-------|
| 80×30 cell grid | ✅ | Custom ScreenWidget with QPainter |
| 16-color palette | ✅ | INPA standard colors |
| Text output | ✅ | text, textout, ftextout |
| Digital output | ✅ | Boolean display with true/false text |
| Analog output | ✅ | Bar graph with format strings |
| Multi-analog output | ✅ | Delegates to analogout |
| Hex dump | ✅ | Binary data display |
| Clear operations | ✅ | ftextclear, clearrect, blankscreen |
| Menu system | ✅ | F1-F10 + Shift+F1-F10 |
| Screen switching | ✅ | Async via QMetaObject::invokeMethod |
| Menu switching | ✅ | Save/restore VM state around nested execute |
| Screen executor | ✅ | ALLOC → INIT → LINE cycles with QTimer |

### Utility Functions
| Function | ID | Status |
|----------|-----|--------|
| settimer | 0x09 | ✅ QMap-based |
| testtimer | 0x0A | ✅ |
| delay | 0x1B | ✅ QThread::msleep (blocks event loop) |
| getdate | 0x1C | ✅ dd.MM.yyyy format |
| gettime | 0x1D | ✅ hh:mm:ss format |
| realtostring | 0x1E | ✅ C-style format |
| stringtoreal | 0x1F | ✅ |
| inttostring | 0x20 | ✅ |
| stringtoint | 0x21 | ✅ Supports hex "0x", binary "0y" |
| hexconvert | 0x22 | ⚠️ Stub (returns 0s) |
| strcat | 0x23 | ✅ |
| strlen | 0x24 | ✅ |
| midstr | 0x25 | ✅ |
| realtoint | 0x26 | ✅ |
| inttoreal | 0x27 | ✅ |
| bytetoint | 0x28 | ✅ Unsigned |
| inttolong | 0x29 | ✅ |
| longtoreal | 0x2A | ✅ |

### File I/O
| Function | ID | Status | Notes |
|----------|-----|--------|-------|
| fileopen | 0x79 | ✅ | r/w/a modes, relative path resolution |
| fileclose | 0x7A | ✅ | |
| filewrite | 0x7B | ✅ | Appends newline |
| fileread | 0x7C | ✅ | Returns EOF flag |

### Structures / Binary Data
| Function | ID | Status |
|----------|-----|--------|
| CreateStructure | 0x9A | ✅ |
| SetStructureMode | 0x9B | ✅ |
| StructureByte | 0x9C | ✅ Read/write |
| StructureInt | 0x9D | ✅ Read/write |
| StructureLong | 0x9E | ✅ Read/write |
| StructureString | 0x9F | ✅ Read/write |

### String Arrays
| Function | ID | Status |
|----------|-----|--------|
| StrArrayCreate | 0x8C | ✅ |
| StrArrayDestroy | 0x8D | ✅ |
| StrArrayWrite | 0x8E | ✅ Dynamic growth |
| StrArrayRead | 0x8F | ✅ |
| StrArrayGetElementCount | 0x90 | ✅ |
| StrArrayDelete | 0x91 | ✅ |

---

## 🆕 Newly Implemented (This Session)

### Input Dialog Functions
| Function | ID | Status | Implementation |
|----------|-----|--------|---------------|
| getinputstate | 0x3E | ✅ | Tracks last dialog result (0=OK, 1=Cancel, 2=No dialog) |
| inputtext | 0x3F | ✅ | QInputDialog::getText modal dialog |
| inputnum | 0x40 | ✅ | QInputDialog::getDouble with min/max |
| inputhex | 0x41 | ✅ | QInputDialog::getText with hex hint |
| inputdigital | 0x42 | ✅ | QInputDialog::getItem with two options |
| input2text | 0x43 | ✅ | Custom QDialog with two QLineEdits |
| input2hexnum | 0x44 | ✅ | Custom QDialog with hex + numeric fields |
| input2hex | 0x45 | ✅ | Custom QDialog with two hex fields |
| input2int | 0x46 | ✅ | Custom QDialog with two integer fields |

### Simulation Functions
| Function | ID | Status | Notes |
|----------|-----|--------|-------|
| simnum | 0x5E | ✅ | Same as inputnum with "SIM:" prefix |
| simdigital | 0x5F | ✅ | Same as inputdigital with "SIM:" prefix |

### PEM Functions (Factory Label Printing - Stubs)
| Function | ID | Status |
|----------|-----|--------|
| PEMInitialisiere | 0x2B | ⚠️ Stub (logs, pops args) |
| PEMProtokollKopf | 0x2C | ⚠️ Stub |
| PEMProtokollZeile | 0x2D | ⚠️ Stub |
| PEMSGZ_Kopfzeile | 0x2E | ⚠️ Stub |
| PEMTrennLinie | 0x2F | ⚠️ Stub |
| PEMEndLinie | 0x30 | ⚠️ Stub |
| PEMLoescheTabZeilenPuffer | 0x31 | ⚠️ Stub |
| PEMUebertrageTabZeilenPuffer | 0x32 | ⚠️ Stub |
| PEMProtokollAusgabe | 0x33 | ⚠️ Stub |
| PEMDruckeEtikett | 0x34 | ⚠️ Stub |
| PEMPrintFormular | 0x35 | ⚠️ Stub |
| PEMPrinter_ff | 0x36 | ⚠️ Stub |
| PEMLoad_formular | 0x37 | ⚠️ Stub (returns false) |
| PEMDefault_besetzen | 0x38 | ⚠️ Stub (returns false) |
| PEMWrite_druckfeld | 0x39-0x3D | ⚠️ Stub (returns false) |

### Print Functions (Stubs)
| Function | ID | Status |
|----------|-----|--------|
| printscreen | 0x17 | ⚠️ Stub |
| printfile | 0x18 | ⚠️ Stub |

---

## ❌ Stubs Only (No Real Implementation)

### EDIABAS / ECU Communication
| Function | ID | Status | Notes |
|----------|-----|--------|-------|
| INPAapiInit | 0x60 | ❌ Stub | Logs only |
| INPAapiEnd | 0x61 | ❌ Stub | Logs only |
| INPAapiJob | 0x62 | ❌ Stub | Logs args, stores ECU name |
| INPAapiResultText | 0x63 | ❌ Stub | Returns hardcoded values for common results |
| INPAapiResultInt | 0x64 | ❌ Stub | Returns 0 |
| INPAapiResultSets | 0x65 | ❌ Stub | Returns 1 |
| INPAapiResultDigital | 0x66 | ❌ Stub | Returns false |
| INPAapiResultAnalog | 0x67 | ❌ Stub | Returns 0.0 |
| INPAapiResultBinary | 0x68 | ❌ Stub | Logs only |
| INPAapiCheckJobStatus | 0x69 | ❌ Stub | Logs only |
| INPAapiFsLesen2 | 0x6A | ❌ Stub | Logs only |
| INPAapiFsLesen | 0x6B | ❌ Stub | Logs only |
| INPAapiFsMode | 0x6C | ❌ Stub | Logs only |

### INP1 API (Direct EDIABAS - No Error Handling)
| Function | ID | Status | Notes |
|----------|-----|--------|-------|
| INP1apiInit | 0x6D | ❌ Stub | Returns true |
| INP1apiEnd | 0x6E | ❌ Stub | No-op |
| INP1apiJob | 0x6F | ❌ Stub | Pops args |
| INP1apiState | 0x70 | ❌ Stub | Returns 0 |
| INP1apiResultText | 0x71 | ❌ Stub | Returns true + hardcoded values |
| INP1apiResultInt | 0x72 | ❌ Stub | Returns true + 0 |
| INP1apiResultSets | 0x73 | ❌ Stub | Returns true + 1 |
| INP1apiResultReal | 0x74 | ❌ Stub | Returns true + 0.0 |
| INP1apiResultBinary | 0x75 | ❌ Stub | Returns true |
| INP1apiErrorCode | 0x76 | ❌ Stub | Returns 0 |
| INP1apiErrorText | 0x77 | ❌ Stub | Returns "OK" |
| GetBinaryDataString | 0x78 | ❌ Stub | Returns empty string |

### DTM (Diagnostic Test Manager)
All 15 DTM functions (0x7D-0x8B) are stubs returning empty strings / true / 0.

### SPS (PLC)
All 5 SPS functions (0x92-0x96) are stubs.

### FAB / ELDI
| Function | ID | Status |
|----------|-----|--------|
| ApiJobFsLesenFAB | 0x97 | ❌ Stub |
| ApiResultFsLesenFAB | 0x98 | ❌ Stub |
| ELDIOpenStartDialog | 0x99 | ❌ Stub |

### State Machine
| Function | ID | Status |
|----------|-----|--------|
| setstatemachine | 0x05 | ❌ Stub |
| setstate | 0x06 | ❌ Stub |
| callstatemachine | 0x07 | ❌ Stub |
| returnstatemachine | 0x08 | ❌ Stub |

### Screen Control
| Function | ID | Status |
|----------|-----|--------|
| select | 0x10 | ❌ Stub (pops arg) |
| deselect | 0x11 | ❌ Stub |
| control | 0x12 | ❌ Stub |
| start | 0x13 | ❌ Stub |
| stop | 0x14 | ❌ Stub |

### Windows Integration
| Function | ID | Status |
|----------|-----|--------|
| winhelp | 0x59 | ❌ Stub |
| winhelpkey | 0x5A | ❌ Stub |
| callwin | 0x5B | ❌ Stub |
| viewopen | 0x5C | ❌ Stub |
| viewclose | 0x5D | ❌ Stub |

### Userbox
| Function | ID | Status |
|----------|-----|--------|
| userboxopen | 0x54 | ❌ Stub (pops args) |
| userboxclose | 0x55 | ❌ Stub |
| userboxclear | 0x56 | ❌ Stub |
| userboxftextout | 0x57 | ❌ Stub |
| userboxsetcolor | 0x58 | ❌ Stub |

---

## 🔧 Known Issues

1. **delay() blocks event loop** - Uses `QThread::msleep()` which freezes the UI. Should use `QTimer` with async callback.

2. **EDIABAS is completely disconnected** - All ECU communication functions return hardcoded defaults. Real EDIABAS integration would require wrapping `api32.dll` / `api64.dll`.

3. **Timers are global** - Uses static `QMap` instead of per-screen scoping as in TypeScript.

4. **messagebox is non-blocking** - Emits signal instead of modal dialog so script continues. This is intentional to avoid freezing but differs from INPA.exe behavior.

5. **ScreenExecutor/StateMachineExecutor declared but not instantiated** - Screen cyclic execution works through MainScheduler but dedicated executor classes are unused.

6. **`__inpa_shutdown__` not executed** - `VM::run()` only calls function 0 (startup), never runs function 1 for cleanup.

7. **CALLE (external DLL calls)** - Simplified stub that pops frame. Full native import provider hook still needed.

8. **LOGTABLE** - Opcode stub pushes Long(0). Logic table data blocks skipped during parse.

9. **File I/O** - Only one file open at a time. No proper error handling.

10. **Structure memory** - Uses raw `reinterpret_cast` (endianness-dependent, fine on x86/x64). No bounds checking beyond buffer size.

---

## 📊 Function Coverage Summary

| Category | Total | Implemented | Stubs | Missing |
|----------|-------|-------------|-------|---------|
| UI Output | 12 | 12 | 0 | 0 |
| UI Input | 11 | 11 | 0 | 0 |
| Menu/Screen | 9 | 4 | 5 | 0 |
| Timer/Date | 4 | 4 | 0 | 0 |
| String/Conversion | 13 | 12 | 1 | 0 |
| File I/O | 4 | 4 | 0 | 0 |
| EDIABAS | 13 | 0 | 13 | 0 |
| INP1 | 12 | 0 | 12 | 0 |
| DTM | 15 | 0 | 15 | 0 |
| String Arrays | 6 | 6 | 0 | 0 |
| Structures | 6 | 6 | 0 | 0 |
| SPS | 5 | 0 | 5 | 0 |
| FAB/ELDI | 3 | 0 | 3 | 0 |
| PEM | 19 | 0 | 19 | 0 |
| Simulation | 2 | 2 | 0 | 0 |
| Windows | 5 | 0 | 5 | 0 |
| Userbox | 5 | 0 | 5 | 0 |
| Print | 2 | 0 | 2 | 0 |
| **Total** | **158** | **61** | **97** | **0** |

---

## 🎯 Comparison to INPA.exe

### What Matches INPA.exe
- ✅ Screen execution model (INIT → LINE cycles)
- ✅ Menu system with F-key navigation
- ✅ 80×30 cell grid display
- ✅ 16-color palette
- ✅ Text/analog/digital output functions
- ✅ Timer system
- ✅ File I/O
- ✅ String arrays and structures
- ✅ Input dialog behavior (modal, OK/Cancel state tracking)

### What Differs from INPA.exe
- ❌ No real EDIABAS/ECU communication (all stubs)
- ❌ No PEM/label printing
- ❌ No Windows help integration
- ❌ No external program spawning (callwin)
- ❌ messagebox is non-blocking (INPA.exe is modal)
- ❌ delay() blocks event loop (INPA.exe processes messages)
- ❌ No printing support

---

## 🚀 Next Steps for Full INPA.exe Compatibility

1. **EDIABAS Integration** - Wrap `api32.dll` / `api64.dll` from real INPA installation
2. **Async delay()** - Replace `QThread::msleep` with `QTimer`
3. **State Machine Execution** - Implement proper state machine lifecycle
4. **Userbox Rendering** - Overlay dialog support on screen widget
5. **Control Session** - Implement select/deselect/control/start/stop for STEUERN
6. **View System** - File viewer for FsLesen reports
7. **Toggle List** - Multi-select dialog for controllable items
8. **CALLE Provider** - Native DLL import hook system

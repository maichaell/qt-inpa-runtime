This is based on IPO file format documentation from the
[emdzej/inpax](https://github.com/emdzej/inpax) project.

# INPA Qt Runtime

A Qt/C++ implementation of a BMW INPA `.IPO` bytecode interpreter and runtime. This project decodes compiled INPA diagnostic script files and executes them with a text-based display, allowing navigation between screens just like the original INPA tool.

## Features

- **Complete IPO Parser**: Supports both v1.x (NCSEXPERT) and v5.x (INPA) bytecode formats
- **Full VM**: Implements all 17 opcodes and 18 ALU operations
- **Screen Execution**: Three-phase lifecycle (ALLOC → INIT → LINE cycle)
- **Menu System**: F-key navigation (F1-F10) with visual menu bar
- **Text Display**: 80×30 cell grid with color support
- **System Functions**: 158 built-in functions (UI, string, conversion, timer, file I/O)
- **State Machines**: Cooperative multitasking support

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    InpaWidget (Qt GUI)                       │
│  ┌─────────┐  ┌──────────────────────────────────────┐     │
│  │ Title   │  │ Screen Display (80x30 cell grid)     │     │
│  │ Bar     │  │                                      │     │
│  └─────────┘  └──────────────────────────────────────┘     │
│  ┌────────────────────────────────────────────────────┐   │
│  │ F1    F2    F3    F4    F5    F6    F7    F8...   │   │
│  │ [Menu Bar - shows active menu items]               │   │
│  └────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                    Main Scheduler                            │
│         (coordinates VM, screens, menu actions)              │
└─────────────────────────────────────────────────────────────┘
                              │
              ┌───────────────┼───────────────┐
              ▼               ▼               ▼
        ┌─────────┐    ┌──────────┐    ┌──────────────┐
        │   VM    │    │  Screen  │    │   State      │
        │(bytecode│    │ Executor │    │   Machine    │
        │executor)│    │(cyclic   │    │   Executor   │
        └─────────┘    │ display) │    └──────────────┘
              │        └──────────┘
              ▼
        ┌─────────┐
        │ UIProvider│  ← Abstract text display interface
        │(cell grid│
        │ & state) │
        └─────────┘
```

## Building

### Requirements

- Qt 5.15+ or Qt 6.x
- CMake 3.16+
- C++17 compiler

### Build Steps

```bash
# Clone/navigate to project
cd qt-inpa-runtime

# Create build directory
mkdir build && cd build

# Configure
cmake ..

# Build
cmake --build . --parallel

# Run
./INPAQtRuntime

# Or with an IPO file
./INPAQtRuntime /path/to/script.ipo
```

### Windows (Visual Studio)

```bash
mkdir build && cd build
cmake .. -G "Visual Studio 17 2022" -DCMAKE_PREFIX_PATH=C:\Qt\6.5.0\msvc2019_64
cmake --build . --config Release
```

## Usage

1. **Open an IPO file**: File → Open IPO (or pass as command-line argument)
2. **Start execution**: Press F5 or File → Start
3. **Navigate menus**: Press F1-F10 keys to activate menu items
4. **Screen navigation**: Scripts switch screens automatically via `setscreen()`

## IPO File Format Support

| Component | Status |
|-----------|--------|
| Header (v1.x / v5.x) | ✅ Full |
| Global variables | ✅ Full |
| Constants (all 9 types) | ✅ Full |
| User functions | ✅ Full |
| Screens (ALLOC/INIT/LINE/CONTROL) | ✅ Full |
| Menus (INIT/ITEM) | ✅ Full |
| State machines | ✅ Basic |
| Logic tables | ⚠️ Skipped (data block not stored) |
| External DLL calls | ⚠️ Stub |

## Bytecode Opcodes

| Opcode | Name | Description |
|--------|------|-------------|
| 0x01 | LOAD | Load variable onto stack |
| 0x02 | PUSHREF | Push reference descriptor |
| 0x03 | LOADINOUTREF | Dereference inout param |
| 0x04 | NOP | No operation |
| 0x05 | MOVE | Pop and assign |
| 0x06 | PUSHR | Push store target |
| 0x07 | PUSHREFSTORE | Push out-param reference |
| 0x08 | ALLOC | Allocate local variable |
| 0x09 | ALU | Arithmetic/logic operation |
| 0x0A | JMP | Unconditional jump |
| 0x0B | JMPNZ | Conditional jump (if false) |
| 0x0C | CALL | Function call |
| 0x0D | CALLE | External DLL call |
| 0x0E | RET | Return |
| 0x0F | FRAME | Push call frame |
| 0x10 | LOGTABLE | Logic table lookup |
| 0x11 | PUSHIMM | Push immediate value |

## Project Structure

```
qt-inpa-runtime/
├── CMakeLists.txt
├── README.md
├── include/
│   ├── ipo_types.h          # Enums, types, structures
│   ├── ipo_parser.h         # IPO file decoder
│   ├── execution_context.h  # Variable scopes, stack
│   ├── ui_provider.h        # Abstract UI interface
│   ├── vm.h                 # Bytecode interpreter
│   ├── screen_executor.h    # Screen lifecycle
│   ├── main_scheduler.h     # Main loop coordinator
│   └── inpa_widget.h        # Qt GUI widget
└── src/
    ├── main.cpp             # Application entry
    ├── ipo_types.cpp        # Type helpers
    ├── ipo_parser.cpp       # File parser
    ├── execution_context.cpp # Stack & variables
    ├── ui_provider.cpp      # Text display logic
    ├── vm.cpp               # VM implementation
    ├── screen_executor.cpp  # Screen execution
    ├── main_scheduler.cpp   # Scheduler
    └── inpa_widget.cpp      # Qt widget
```




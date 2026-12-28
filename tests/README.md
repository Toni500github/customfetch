# Tests

customfetch's tests, with [Catch2](https://github.com/catchorg/Catch2)'s amalgamated files in `catch2/` (see
`VENDORED.md`):

| File | Tags | What |
|---|---|---|
| `parse.cpp` | `[parse]` | the tag parser's output today, as golden strings: text and escapes, color tags (names, hex, modifiers, auto colors, `-N`), module tags and their arguments, `$(cmd)`, `$[...]`, `$%value,total%`, a logo line's visible text, lines a module replaces its own with, evaluating a parsed line again |
| `config.cpp` | `[config]` | the generated config loads with its defaults, options from the file, `[colors]` (names, cycles, invalid entries), `--override`, `NO_COLOR` |
| `registry.cpp` | `[registry]` | `ModuleRegistry`: lookup by full path, names already taken, the order modules are listed in |
| `display.cpp` | `[display]` | the logo and the layout joined, with every logo position, the offset and the paddings, and the lines' order, the errors of several lines, from what a real run prints. Linux only, and not when cross-compiled |
| `terminal.cpp` | `[terminal]` | real runs in a pseudo-terminal: `$<user.terminal>` from a shell, scripts, nested shells and `script`, and the layout next to an image logo. As `display.cpp`, only on Linux |
| `util.cpp` | `[util]` | `util/strings.hpp`, `util/color.hpp`, `util/paths.hpp`, `util/pci.hpp`, `read_exec()` |

```bash
make BUILD_TESTS=1 test                    # or: cmake -B build -DBUILD_TESTS=ON && cmake --build build && ctest --test-dir build -V
build/release/tests/cufetch_tests          # every test
build/release/tests/cufetch_tests "[parse]" -s   # by tag, printing every check
```

CI also runs them, and a layout with every module, under ThreadSanitizer. `tsan.supp` leaves out what it reports in GLib.

`BUILD_TESTS` is read when the build folder is configured; the Makefile re-configures it when the flag changes.

`main.cpp` makes a temporary folder for the run, points `XDG_CONFIG_HOME` and `XDG_CACHE_HOME` into it, and loads the
default config from there into `g_config`, which the parser reads.

Tests tagged `[!mayfail]` are known bugs (listed in `REFACTOR.md`), written as the behaviour they should have; they
are reported but don't fail the run. Drop the tag once the bug is fixed.

The parser keeps the auto colors (`${auto}`, the logo's colors) in a list for the whole process, so only red appears
in the logo lines the tests parse, and the order the tests run in doesn't matter.

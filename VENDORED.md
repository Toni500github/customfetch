# Vendored libraries

The upstream commit each library in `include/libs/`, `src/libs/` and `tests/catch2/` was last pulled from.
Update the commit and date here whenever a library is updated, and re-apply the local patches.

| Library | Upstream commit | Date | Local patches |
|---|---|---|---|
| {fmt} | https://github.com/fmtlib/fmt/commit/3e13da762f75269320e5b424c75d1e4744d2ea9f | 2026-12-14 | |
| toml++ | https://github.com/marzer/tomlplusplus/commit/9df962aa58ccb34fbb605bc0f008d56a9257e1bc | 2026-12-14 | `toml.hpp` renamed to `toml++.hpp` |
| tiny-process-library | https://gitlab.com/eidheim/tiny-process-library/-/commit/8bbb5a211c5c9df8ee69301da9d22fb977b27dc1 | 2025-01-07 | `process.hpp` (both copies): `~Process()` has default visibility; `process_unix.cpp`: `_exit()` in the child, Android `_CS_PATH` fallback, the child closes its fds with `close_range()` on Linux |
| dylib | https://github.com/martin-olivier/dylib/commit/36ac53e0836affe054f701317b472e5cdd711e58 | 2026-08-03 | `dylib.cpp`: a name without a `/` goes through the loader's search path; libraries load with `RTLD_NODELETE` |
| getopt_port | https://github.com/kimgr/getopt_port/commit/9d3d387087d252970923db7f297f681622c4e026 | 2024-03-03 | `getopt.h` renamed to `getopt_port.h` |
| simpleson | https://github.com/gregjesl/simpleson/commit/5de8b8138f6f2e5f64a918d92fb37d43dbb255ee | 2022-12-08 | |
| stb_image | https://github.com/nothings/stb/commit/21866938dc8288aec83f31bb02e655a0d3847cd7 | 2026-12-11 | |
| utfcpp | https://github.com/nemtrif/utfcpp/commit/e8d9f678e249b8553a168c5b3656231745428a33 | 2026-12-05 | Only `checked.h` and the headers it includes, from `source/utf8/` |
| Catch2 | https://github.com/catchorg/Catch2/commit/35d98071b9871d8be82c136e7e4f223be5261ffc | 2026-11-23 | Only `extras/catch_amalgamated.{hpp,cpp}` |
| RapidXml | Release 1.13 from https://rapidxml.sourceforge.net (no git repository) | 2009-05-13 | |

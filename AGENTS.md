# boat

- Keep changes minimal and follow the surrounding code style.
- Preserve the public API unless explicitly asked to change it.
- Use C++23 and header-only Boost libraries.
- Keep headers self-contained and independent of include order.
- Format only changed C++ code with the repository's `.clang-format`.
- Keep functions within 40 lines. Menu construction can be longer.
- Where practical, keep files below the next whole KiB.
- Within each boat module, keep filenames unique across directories.
- Use `detail` in either the path or the namespace, never both.
- Cover bug fixes with regression tests where practical.
- After header changes, rebuild affected tests with `make -B` or `nmake /A`.
- Run relevant tests and remove temporary build artifacts.

See [README.md](README.md#build-from-source) for build instructions.

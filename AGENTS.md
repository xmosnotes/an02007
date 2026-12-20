
# XMOS Application Note Agent Guidance

Before making changes, read the repository-specific guidance below and the
[XMOS agent instructions](https://github.com/xmos/xskills/blob/main/AGENTS.md).
Follow the central instructions to identify and consult relevant xskills guidance.

If central guidance is inaccessible, use this repository's README and relevant
documentation, and report the access limitation and any material verification gaps.

## Repository-Specific Guidance

The [application note](doc/rst/an02007.rst) includes functions directly from
[`crc.c`](app_an02007/src/crc.c). If you rename or reorder functions, check
the `literalinclude` boundaries and the rendered examples. Keep the direct
CRC reference independent of the instruction models.

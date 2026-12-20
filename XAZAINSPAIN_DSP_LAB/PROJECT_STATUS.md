# Project status — 2026-12-20

| Module | Version | State | Evidence |
|---|---|---|---|
| 000 XazaDSP Core | 1.0.0 | Implemented | `00_CORE/tests` 18 cases pass (Linux GCC) |
| 039 XAZA Precision Clip | 1.0.0 | Implemented, Linux-validated | 9 engine tests pass; pluginval 1.0.4 strictness 10 pass (44.1/48/96 kHz, GUI under Xvfb); `Benchmarks/results/` |
| 001 Parametric EQ | — | Next | `NEXT_TASK.md` |
| Other 73 items | — | Not started | `MASTER_PLAN.md` |

## Platforms
- Linux x64: built and tested in this lab.
- Windows 11 x64 / macOS: built, tested and pluginval-checked by `.github/workflows/lab-precision-clip.yml`. No local Windows run yet.
- DAW (REAPER/FL Studio): not tested yet — see KNOWN_ISSUES.md.

## Sanitizers
- ASan+UBSan (GCC, -O1, Debug), 2026-12-20: Core 18 cases and Clip 9 cases pass with no sanitizer reports.

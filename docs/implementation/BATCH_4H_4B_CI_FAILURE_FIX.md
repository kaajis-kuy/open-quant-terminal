# Batch 4H-4B — CI build failure and correction

Date: 2026-11-30

## Failure evidence

GitHub Actions run #933 on commit `6e2f551398563bba8eab96a030a021b5674e3798`:
- Configure: passed.
- Build: failed while compiling `tests/tst_main_window.cpp`.
- Run tests: skipped because build failed.
- Root cause: Qt's typed `QObject::findChild<T>()` requires the target type to declare `Q_OBJECT`. The test used `findChild<TechnicalIndicatorPanel*>` and `findChild<ResearchChartWidget*>`, but these lightweight QWidget subclasses intentionally do not declare `Q_OBJECT`.

## Correction

Commit `236db88d20a0edd000f87ee217acad4ff9da5b30` changes the test to locate both objects as `QWidget*` by object name, then cast to their concrete types after null checks. This retains the lightweight widgets and avoids adding unnecessary meta-object declarations.

## Verification status

A new automatic GitHub Actions run #934 was queued for the correction commit. Its build/test outcome is not yet known. Do not mark Batch 4H-4B verified until the run completes and its Configure, Build and CTest steps are inspected. No local X230 testing is requested; the agreed runtime verification gate remains after Batch 6.

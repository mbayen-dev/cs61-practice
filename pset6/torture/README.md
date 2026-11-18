# Pset 6 torture tests

These tests are ours. Like the tests in `t/`, they are named after the feature
they test. Run one test with `make check-torture/NAME` and all of them with
`make check-torture`; `make check-NAME` runs the matching tests in `t/`,
`tt/`, and `torture/` together.

The `perf` tests check performance as well as correctness. Sanitizers slow the
IO61 programs down, so run `make SAN=0 check-perf` to measure performance.

The `lock` tests use `ftxlocktest` to check your file range locks directly,
including locks on unaligned and overlapping ranges and on ranges far past the
end of the file.

The `audit` tests use `ftxaudit`, which reads a ledger from many threads at
once with `io61_read`.

# Pset 6 tests directory

You can populate this directory with whatever default tests you’d like. Any
file named `*.cc` is treated as a default test: a program that uses
`io61_tester` (see `iotest.hh`) to run IO61 programs and check the results.
Build and run a test with `make check-TESTNAME`, or run a built test on the
command line with a command like `t/TESTNAME`. Exiting with status 0 means
the test passed; exiting with any other status means it failed.

Name each test after the feature it tests, as in `t/xfer-mytest.cc`, so
that `make check-xfer` runs it along with the other xfer tests.
Performance tests call `report_timing()` after checking their results.
The current tests are phased as follows:

* Phase 1: `lock`, `xfer`
* Phase 2: `fine`, `rocket`
* Phase 3: `blocking`
* Phase 4: `chain`, `audit`, `big`

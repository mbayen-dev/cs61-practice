// Test: Performance of `ftxxfer` on a database larger than the IO61 cache
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("bigaccounts.fdb", 20000);
    t.set_time_limit(60);
    t.run("ftxxfer -n 10000 bigaccounts.fdb new.fdb");
    t.check_accounts("bigaccounts.fdb", "new.fdb");
    t.report_timing();
}

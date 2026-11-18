// Test: Performance of `ftxxfer` with 8 threads
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.set_time_limit(60);
    t.run("ftxxfer -j 8 -n 5000 accounts.fdb new.fdb");
    t.check_accounts("accounts.fdb", "new.fdb");
    t.report_timing();
}

// Test: Performance of `ftxrocket` with 2 SBF threads
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.set_time_limit(60);
    t.run("ftxrocket -J2 -n 10000 accounts.fdb new.fdb");
    t.check_accounts("accounts.fdb", "new.fdb");
    t.report_timing();
}

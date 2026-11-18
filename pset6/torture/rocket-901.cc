// Test: `ftxrocket` with 8 threads, 4 of them SBF threads
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.run("ftxrocket -j 8 -J 4 -n 1000 accounts.fdb new.fdb");
    t.check_accounts("accounts.fdb", "new.fdb");
}

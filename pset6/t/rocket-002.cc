// Test: `ftxrocket` with 2 SBF threads preserves the exchange total
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.run("ftxrocket -J2 -n 2000 accounts.fdb new.fdb");
    t.check_accounts("accounts.fdb", "new.fdb");
}

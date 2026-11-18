// Test: 16 threads waiting for a lock block rather than poll
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.run("ftxlocktest -j 16 -D 1 wait accounts.fdb");
}

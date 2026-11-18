// Test: Threads can hold locks on distant accounts in a large database
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("bigaccounts.fdb", 20000);
    t.run("ftxlocktest disjoint bigaccounts.fdb");
}

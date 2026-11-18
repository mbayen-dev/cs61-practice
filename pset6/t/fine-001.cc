// Test: Threads can hold locks on distant accounts at the same time
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.run("ftxlocktest disjoint accounts.fdb");
}

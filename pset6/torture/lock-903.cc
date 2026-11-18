// Test: Locks on ranges far past the end of the file are mutually exclusive
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    t.run("ftxlocktest -j 4 -n 10000 stressfar accounts.fdb");
}

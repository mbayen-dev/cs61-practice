// Test: Threads waiting for a lock block rather than poll
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.accounts_file("accounts.fdb", 512);
    // The main thread holds a lock for 1 second while 4 threads wait for
    // it; `ftxlocktest` fails if the waiting threads use too much CPU time
    t.run("ftxlocktest -j 4 -D 1 wait accounts.fdb");
}

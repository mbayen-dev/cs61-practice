// Test: Byte I/O reads 400,000 bytes of `/dev/urandom` in reverse
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    // Every seek on `/dev/urandom` succeeds, and every read returns new
    // random bytes. `randcheck61` fails if its input doesn't look random,
    // which can happen if your IO61 returns the same bytes more than once.
    t.run("reverse61 -s 400000 -o out.bin /dev/urandom && randcheck61 out.bin");
    assert(t.file_contents("out.bin").size() == 400000);
}

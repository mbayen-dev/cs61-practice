// Test: Byte I/O reads from `/dev/urandom`, which has no size
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    // `/dev/urandom` has no size and cannot be memory-mapped
    t.run("cat61 -s 4096 -o out.bin /dev/urandom");
    assert(t.file_contents("out.bin").size() == 4096);
}

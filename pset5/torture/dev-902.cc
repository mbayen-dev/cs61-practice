// Test: Byte I/O reads `/dev/zero` in reverse
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    // `/dev/zero` has no size, but every seek on it succeeds
    t.run("reverse61 -s 500000 -o out.bin /dev/zero");
    assert(t.file_contents("out.bin") == std::string(500000, '\0'));
}

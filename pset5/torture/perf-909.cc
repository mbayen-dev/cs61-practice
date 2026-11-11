// Test: Performance of byte I/O reading `/dev/zero` in reverse
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.run("reverse61 -s 5m -o out.bin /dev/zero");
    assert(t.file_contents("out.bin") == std::string(5 << 20, '\0'));
    t.report_timing();
}

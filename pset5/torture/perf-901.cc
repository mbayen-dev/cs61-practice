// Test: Performance of byte reads and 8 KiB block writes on a medium file
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 12 << 20);
    // `-R` reads each block one byte at a time, using `io61_readc`
    t.run("blockcat61 -R -b 8192 -o out.txt in.txt");
    assert(t.file_contents("out.txt") == t.file_contents("in.txt"));
    t.report_timing();
}

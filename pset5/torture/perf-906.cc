// Test: Performance of block I/O with random block sizes on a large file
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 64 << 20);
    // Each block is between 1 and 4096 bytes long
    t.run("varblockcat61 -o out.txt in.txt");
    assert(t.file_contents("out.txt") == t.file_contents("in.txt"));
    t.report_timing();
}

// Test: Performance of random-order 4 KiB block I/O on a large file, with limited memory
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 64 << 20);
    // On Linux, `-A 10m` limits the program to 10 MiB of memory
    t.run("shufflecat61 -A 10m -r 6582 -o out.txt in.txt");
    assert(t.file_contents("out.txt") == t.file_contents("in.txt"));
    t.report_timing();
}

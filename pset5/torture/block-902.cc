// Test: Block writes with an odd block size copy a small file
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 32 << 10);
    // `blockwrite61` reads with stdio and writes with IO61
    t.run("blockwrite61 -b 1021 -o out.txt in.txt");
    assert(t.file_contents("out.txt") == t.file_contents("in.txt"));
}

// Test: Performance of byte I/O on a medium file, read with a 2-byte stride
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 12 << 20);
    // `stridecat61 -t 2` reads the bytes at even positions, then the bytes
    // at odd positions
    t.run("stridecat61 -t 2 -o out.txt in.txt");
    std::string in = t.file_contents("in.txt"), expected;
    for (size_t start = 0; start != 2; ++start) {
        for (size_t pos = start; pos < in.size(); pos += 2) {
            expected += in[pos];
        }
    }
    assert(t.file_contents("out.txt") == expected);
    t.report_timing();
}

// Test: Performance of 3 MiB-stride byte I/O on a medium file, with limited memory
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 12 << 20);
    // `stridecat61 -t 3m` reads bytes at positions 0, 3 MiB, 6 MiB, 9 MiB,
    // then 1, 3 MiB + 1, 6 MiB + 1, ..., and so on. On Linux, `-A 10m`
    // limits the program to 10 MiB of memory.
    t.run("stridecat61 -A 10m -t 3m -o out.txt in.txt");
    std::string in = t.file_contents("in.txt"), expected;
    for (size_t start = 0; start != (3 << 20); ++start) {
        for (size_t pos = start; pos < in.size(); pos += 3 << 20) {
            expected += in[pos];
        }
    }
    assert(t.file_contents("out.txt") == expected);
    t.report_timing();
}

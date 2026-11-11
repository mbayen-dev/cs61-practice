// Test: Performance of reverse byte I/O on a medium file, with limited memory
#include "iotest.hh"
#include <algorithm>

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 12 << 20);
    // On Linux, `-A 10m` limits the program to 10 MiB of memory
    t.run("reverse61 -A 10m -o out.txt in.txt");
    std::string expected = t.file_contents("in.txt");
    std::reverse(expected.begin(), expected.end());
    assert(t.file_contents("out.txt") == expected);
    t.report_timing();
}

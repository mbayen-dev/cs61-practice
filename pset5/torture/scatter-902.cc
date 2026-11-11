// Test: Scattering a file into three, line by line
#include "iotest.hh"
#include <algorithm>

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 90 << 10);
    // `-l` reads lines, up to 128 bytes at a time, using `io61_readc`, and
    // writes each to the next output in turn
    t.run("scattergather61 -b 128 -l -o out1.txt -o out2.txt -o out3.txt in.txt");
    std::string in = t.file_contents("in.txt");
    std::vector<std::string> expected(3);
    size_t out = 0;
    for (size_t pos = 0; pos < in.size(); ) {
        size_t end = std::min({in.find('\n', pos), in.size() - 1, pos + 127}) + 1;
        expected[out] += in.substr(pos, end - pos);
        out = (out + 1) % 3;
        pos = end;
    }
    assert(t.file_contents("out1.txt") == expected[0]);
    assert(t.file_contents("out2.txt") == expected[1]);
    assert(t.file_contents("out3.txt") == expected[2]);
}

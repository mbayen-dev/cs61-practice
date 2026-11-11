// Test: Writing a file in a strided order
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 32 << 10);
    // `wstridecat61 -b 8 -t 128` writes 8-byte blocks at positions 0, 128,
    // 256, ..., then 8, 136, 264, ..., and so on
    t.run("wstridecat61 -b 8 -t 128 in.txt > out.txt");
    std::string in = t.file_contents("in.txt"), expected(in.size(), '\0');
    size_t inpos = 0;
    for (size_t start = 0; start != 128; start += 8) {
        for (size_t pos = start; pos < in.size(); pos += 128) {
            expected.replace(pos, 8, in, inpos, 8);
            inpos += 8;
        }
    }
    assert(t.file_contents("out.txt") == expected);
}

// Test: Reading a file in a strided order
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 32 << 10);
    // `stridecat61 -b 2 -t 10` reads 2-byte blocks at positions 0, 10,
    // 20, ..., then 2, 12, 22, ..., then 4, 14, 24, ..., and so on
    t.run("stridecat61 -b 2 -t 10 in.txt > out.txt");
    std::string in = t.file_contents("in.txt"), expected;
    for (size_t start = 0; start != 10; start += 2) {
        for (size_t pos = start; pos < in.size(); pos += 10) {
            expected += in.substr(pos, 2);
        }
    }
    assert(t.file_contents("out.txt") == expected);
}

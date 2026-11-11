// Test: Scattering and gathering three files into four, in 509-byte blocks
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in1.txt", 90 << 10);
    t.text_file("in2.txt", 90 << 10, 1);
    // `scattergather61` reads a block from each input in turn and writes
    // each block to the next output in turn. `in1.txt` is opened twice, and
    // each copy is read independently.
    t.run("scattergather61 -b 509 -o out1.txt -o out2.txt -o out3.txt"
          " -o out4.txt -i in1.txt -i in2.txt -i in1.txt");
    std::string in1 = t.file_contents("in1.txt");
    std::string in2 = t.file_contents("in2.txt");
    // The inputs have the same size, so they run out at the same time
    std::vector<std::string> expected(4);
    size_t out = 0;
    for (size_t pos = 0; pos < in1.size(); pos += 509) {
        for (auto in : {&in1, &in2, &in1}) {
            expected[out] += in->substr(pos, 509);
            out = (out + 1) % 4;
        }
    }
    assert(t.file_contents("out1.txt") == expected[0]);
    assert(t.file_contents("out2.txt") == expected[1]);
    assert(t.file_contents("out3.txt") == expected[2]);
    assert(t.file_contents("out4.txt") == expected[3]);
}

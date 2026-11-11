// Test: Byte I/O overwrites the middle of an existing file
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 32 << 10);
    // `writeat61 -p 8188` seeks to position 8188 in `out.txt` (without
    // truncating it), then writes its input there
    t.run("cat in.txt > out.txt;"
          " cat61 -s 1992 in.txt | writeat61 -p 8188 -o out.txt");
    std::string expected = t.file_contents("in.txt");
    expected.replace(8188, 1992, expected.substr(0, 1992));
    assert(t.file_contents("out.txt") == expected);
}

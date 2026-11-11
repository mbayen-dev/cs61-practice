// Test: Byte I/O copies a file through pipes
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 32 << 10);
    t.run("cat in.txt | cat61 | cat > out.txt");
    assert(t.file_contents("out.txt") == t.file_contents("in.txt"));
}

// Test: Performance of 1 KiB block I/O through pipes
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 12 << 20);
    t.run("cat in.txt | blockcat61 -b 1024 | cat > out.txt");
    assert(t.file_contents("out.txt") == t.file_contents("in.txt"));
    t.report_timing();
}

// Test: Byte I/O writes to a slow pipe while signals interrupt it
#include "iotest.hh"

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 90 << 10);
    // `carefulcat61 -a 0.001` receives a signal every millisecond, so a
    // `write` that blocks on the full pipe can return early, either with a
    // short count or with error `EINTR`. `syscall-carefulblockcat61` reads
    // the pipe slowly, in 117-byte blocks, without using your IO61. (On
    // Linux, this test fails with `IO61=stdio`: when a signal interrupts a
    // write, glibc’s stdio discards the data left in its buffer.)
    t.run("carefulcat61 -a 0.001 in.txt"
          " | syscall-carefulblockcat61 -D 0.002 -b 117 -y > out.txt");
    assert(t.file_contents("out.txt") == t.file_contents("in.txt"));
}

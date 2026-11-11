// Test: Performance of byte I/O on a medium file, with jumps to the end and limited memory
#include "iotest.hh"
#include <algorithm>
#include <random>

// endorder_output(in)
//    Returns the output of `endorder61 -B 4096` on `in`. `endorder61`
//    copies blocks of random sizes from random positions, so this function
//    makes the same random choices it does.
std::string endorder_output(std::string_view in) {
    size_t block_size = 1024, max_block_size = 4096, size = in.size();
    std::mt19937 engine(83419);   // `endorder61`'s random seed
    std::uniform_int_distribution<size_t> block_distrib(block_size, max_block_size);
    // Blocks come from before the table at the end of the input
    size_t end_block = 16 * ((size - 1) / block_size + 1);
    size_t end_offset = (size - end_block) / block_size * block_size;
    std::string out;
    while (out.size() < size) {
        size_t len = std::min(block_distrib(engine), size - out.size());
        size_t pos = 0;
        if (len < end_offset) {
            std::uniform_int_distribution<size_t> pos_distrib(0, end_offset - len);
            pos = pos_distrib(engine);
        }
        out += in.substr(pos, len);
    }
    return out;
}

int main(int argc, char* argv[]) {
    io61_tester t(argc, argv);
    t.text_file("in.txt", 12 << 20);
    // Before each block, `endorder61` reads 16 bytes from a table at the
    // end of the input. It then copies a block of random size (between 1
    // KiB and 4 KiB) from a random position. `-RW` reads and writes each
    // block one byte at a time. On Linux, `-A 10m` limits the program to
    // 10 MiB of memory.
    t.run("endorder61 -A 10m -RW -B 4096 -o out.txt in.txt");
    assert(t.file_contents("out.txt") == endorder_output(t.file_contents("in.txt")));
    t.report_timing();
}

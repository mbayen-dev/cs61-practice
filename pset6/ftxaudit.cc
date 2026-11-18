#include "ftxdb.hh"
#include <atomic>
#include <thread>
#include <sys/resource.h>

// Usage: ./ftxaudit [-j NTHREADS] [LEDGER]
//    Audit LEDGER (default `/tmp/ledger.fdb`), a ledger written by
//    `ftxblockchain`. NTHREADS threads read the ledger’s 16-byte records
//    concurrently, using `io61_read` on a single shared `io61_file`, and
//    check that each record is well formed and that the transfers sum to
//    zero. Prints an error message and exits with status 1 if the audit
//    fails.

static io61_file* f;
static std::atomic<size_t> nrecords;
static std::atomic<long> total;
static std::atomic<int> nerrors;

// Return true iff `buf` is a well-formed ledger record, storing its amount
// in `*amount`
static bool parse_record(const char* buf, long* amount) {
    // name: 1-7 alphanumeric characters, padded with spaces to 8 characters
    size_t off = 0;
    while (off != 8 && isalnum((unsigned char) buf[off])) {
        ++off;
    }
    if (off == 0 || off == 8) {
        return false;
    }
    while (off != 8 && buf[off] == ' ') {
        ++off;
    }
    if (off != 8) {
        return false;
    }
    // amount: signed number padded with spaces to 7 characters, then newline
    while (off != 15 && buf[off] == ' ') {
        ++off;
    }
    if (off == 15 || (buf[off] != '+' && buf[off] != '-') || buf[15] != '\n') {
        return false;
    }
    char* end;
    *amount = strtol(&buf[off], &end, 10);
    return end == &buf[15] && end != &buf[off + 1];
}

static void audit_thread() {
    char buf[16];
    size_t n = 0;
    long sum = 0;
    while (true) {
        ssize_t nr = io61_read(f, buf, sizeof(buf));
        if (nr == 0) {
            break;
        }
        long amount;
        if (nr != ssize_t(sizeof(buf)) || !parse_record(buf, &amount)) {
            if (nerrors++ < 5) {
                fprintf(stderr, "ftxaudit: bad record (%zd bytes): `%.*s`\n",
                        nr, int(std::max(nr, ssize_t(0))), buf);
            }
            if (nr < 0) {
                break;
            }
            continue;
        }
        ++n;
        sum += amount;
    }
    nrecords += n;
    total += sum;
}

int main(int argc, char* argv[]) {
    io61_args args = io61_args("j:").set_nthreads(4).parse(argc, argv);
    const char* filename = args.input_file ? args.input_file : "/tmp/ledger.fdb";
    f = io61_open_check(filename, O_RDONLY);
    off_t size = io61_filesize(f);

    double start_time = monotonic_timestamp();
    std::vector<std::thread> th;
    for (int i = 0; i != args.nthreads; ++i) {
        th.emplace_back(audit_thread);
    }
    for (auto& t : th) {
        t.join();
    }
    double end_time = monotonic_timestamp();
    io61_close(f);

    if (size >= 0 && size_t(size) != nrecords * 16 && nerrors == 0) {
        fprintf(stderr, "ftxaudit: read %zu records from a %jd-byte ledger\n",
                size_t(nrecords), intmax_t(size));
        ++nerrors;
    }
    if (total != 0) {
        fprintf(stderr, "ftxaudit: transfers sum to %ld, expected 0\n", long(total));
        ++nerrors;
    }

    struct rusage usage;
    int r = getrusage(RUSAGE_SELF, &usage);
    assert(r == 0);
    fprintf(stderr, "%d %s, %zu %s, %d.%06ds CPU time, %.6fs real time\n",
            args.nthreads, args.nthreads == 1 ? "thread" : "threads",
            size_t(nrecords), nrecords == 1 ? "record" : "records",
            (int) usage.ru_utime.tv_sec, (int) usage.ru_utime.tv_usec,
            end_time - start_time);
    if (nerrors != 0) {
        fprintf(stderr, "ftxaudit: FAILED\n");
        exit(1);
    }
}

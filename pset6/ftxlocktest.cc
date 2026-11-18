#include "ftxdb.hh"
#include <atomic>
#include <cinttypes>
#include <string>
#include <thread>
#include <sys/resource.h>

// Usage: ./ftxlocktest [-j NTHREADS] [-n NOPS] [-D DELAY] TEST [FILE]
//    Test the IO61 file range lock functions on FILE (default
//    `accounts.fdb`), which is not modified. Prints an error message and
//    exits with status 1 if the test fails. TEST is one of:
//
//    exclude   Locks held by one thread exclude overlapping locks by other
//              threads.
//    disjoint  Locks held by one thread do not exclude distant locks by
//              other threads.
//    wait      NTHREADS threads wait for a lock held by another thread for
//              DELAY seconds (default 1). They must block, rather than poll:
//              the process may use at most DELAY/2 seconds of CPU time
//              while they wait.
//    stress    NTHREADS threads each lock NOPS random ranges and check
//              that no other thread holds an overlapping range.
//    stressfar Like `stress`, but the ranges start 1 GiB past the start
//              of the file.

static io61_args args;
static io61_file* f;
static std::atomic<int> nerrors;

// Return the CPU time this process has used, in seconds
static double cpu_time() {
    struct rusage usage;
    int r = getrusage(RUSAGE_SELF, &usage);
    assert(r == 0);
    return usage.ru_utime.tv_sec + usage.ru_utime.tv_usec * 1e-6
        + usage.ru_stime.tv_sec + usage.ru_stime.tv_usec * 1e-6;
}

#define CHECK(expr) do { \
        if (!(expr)) { \
            fprintf(stderr, "ftxlocktest.cc:%d: check failed: %s\n", __LINE__, #expr); \
            ++nerrors; \
        } \
    } while (false)


// Return true iff some other thread can lock [off, off + len)
static bool other_thread_can_lock(off_t off, off_t len) {
    int r = -1;
    std::thread th([&] () {
        r = io61_try_lock(f, off, len, LOCK_EX);
        if (r == 0) {
            io61_unlock(f, off, len);
        }
    });
    th.join();
    return r == 0;
}


// exclude
static void test_exclude() {
    // A lock on [12, 27) excludes overlapping ranges
    CHECK(io61_lock(f, 12, 15, LOCK_EX) == 0);
    for (auto [off, len] : std::initializer_list<std::pair<off_t, off_t>>{
            {12, 15}, {25, 40}, {0, 13}, {26, 1}, {12, 1}, {14, 2}, {0, 4096}
        }) {
        if (other_thread_can_lock(off, len)) {
            fprintf(stderr, "ftxlocktest: [%jd, %jd) locked, but another thread could lock [%jd, %jd)\n",
                    intmax_t(12), intmax_t(27), intmax_t(off), intmax_t(off + len));
            ++nerrors;
        }
    }

    // Zero-length ranges are always lockable
    CHECK(other_thread_can_lock(20, 0));

    // A thread can hold several nonoverlapping locks
    CHECK(io61_lock(f, 64, 16, LOCK_EX) == 0);
    CHECK(io61_try_lock(f, 128, 16, LOCK_EX) == 0);
    CHECK(!other_thread_can_lock(64, 16));
    CHECK(!other_thread_can_lock(130, 4));

    // After unlocking, other threads can lock the ranges
    CHECK(io61_unlock(f, 12, 15) == 0);
    CHECK(io61_unlock(f, 64, 16) == 0);
    CHECK(io61_unlock(f, 128, 16) == 0);
    CHECK(other_thread_can_lock(25, 40));
    CHECK(other_thread_can_lock(0, 4096));
}


// disjoint
static void test_disjoint() {
    off_t size = io61_filesize(f);
    CHECK(size >= 8192);

    // Hold a lock on the first account
    CHECK(io61_lock(f, 0, 16, LOCK_EX) == 0);

    // Other threads can lock distant accounts
    CHECK(other_thread_can_lock(size / 2, 16));
    CHECK(other_thread_can_lock(size - 16, 16));

    // Two threads can hold distant locks at the same time
    std::atomic<int> state = 0;
    std::thread th([&] () {
        int r = io61_try_lock(f, size / 2, 16, LOCK_EX);
        CHECK(r == 0);
        state = 1;
        while (state != 2) {
            std::this_thread::yield();
        }
        if (r == 0) {
            io61_unlock(f, size / 2, 16);
        }
    });
    while (state != 1) {
        std::this_thread::yield();
    }
    CHECK(other_thread_can_lock(size - 16, 16));
    CHECK(!other_thread_can_lock(size / 2, 16));
    state = 2;
    th.join();

    CHECK(io61_unlock(f, 0, 16) == 0);
}


// wait
static void test_wait() {
    double delay = args.delay > 0 ? args.delay : 1.0;
    std::atomic<bool> held = false;
    std::atomic<int> nacquired = 0;

    // Main thread holds a lock on [0, 64)
    CHECK(io61_lock(f, 0, 64, LOCK_EX) == 0);
    held = true;

    // Other threads lock overlapping ranges and must wait
    std::vector<std::thread> th;
    for (int i = 0; i != args.nthreads; ++i) {
        th.emplace_back([&, i] () {
            off_t off = (i * 16) % 64;
            CHECK(io61_lock(f, off, 16, LOCK_EX) == 0);
            if (held) {
                fprintf(stderr, "ftxlocktest: thread %d acquired a lock on [%jd, %jd) that another thread held\n",
                        i, intmax_t(off), intmax_t(off + 16));
                ++nerrors;
            }
            ++nacquired;
            CHECK(io61_unlock(f, off, 16) == 0);
        });
    }

    // Let the threads start waiting, then measure CPU time while they wait
    usleep(100'000);
    double cpu_start = cpu_time();
    usleep(unsigned(delay * 1'000'000));
    double cpu_waiting = cpu_time() - cpu_start;
    if (cpu_waiting > delay / 2) {
        fprintf(stderr, "ftxlocktest: waiting threads used %.3fs of CPU time in %.3fs (are they polling?)\n",
                cpu_waiting, delay);
        ++nerrors;
    }
    held = false;
    CHECK(io61_unlock(f, 0, 64) == 0);
    for (auto& t : th) {
        t.join();
    }
    CHECK(nacquired == args.nthreads);
}


// stress
static constexpr off_t stress_size = 1024;
static std::atomic<int> stress_owner[stress_size];
static off_t stress_base = 0;

static void stress_thread(int tid, unsigned seed) {
    std::mt19937 randomness(seed);
    std::uniform_int_distribution<off_t> pick_off(0, stress_size - 1);
    std::uniform_int_distribution<off_t> pick_len(1, 64);
    std::uniform_int_distribution pick_mode(0, 3);

    for (size_t i = 0; i != args.noperations; ++i) {
        off_t off = pick_off(randomness);
        off_t len = std::min(pick_len(randomness), stress_size - off);
        int mode = pick_mode(randomness);
        if (mode == 0) {
            // 16-byte-aligned account lock
            off = (off / 16) * 16;
            len = 16;
        }
        if (mode == 1) {
            if (io61_try_lock(f, stress_base + off, len, LOCK_EX) != 0) {
                continue;
            }
        } else {
            CHECK(io61_lock(f, stress_base + off, len, LOCK_EX) == 0);
        }

        // Claim the range; no other thread may own any of it
        bool ok = true;
        for (off_t x = off; x != off + len; ++x) {
            int prev = stress_owner[x].exchange(tid + 1);
            if (prev != 0 && ok) {
                fprintf(stderr, "ftxlocktest: thread %d locked [%jd, %jd), but thread %d also held offset %jd\n",
                        tid, intmax_t(stress_base + off), intmax_t(stress_base + off + len),
                        prev - 1, intmax_t(stress_base + x));
                ++nerrors;
                ok = false;
            }
        }
        std::this_thread::yield();
        for (off_t x = off; x != off + len; ++x) {
            int expected = tid + 1;
            stress_owner[x].compare_exchange_strong(expected, 0);
        }

        CHECK(io61_unlock(f, stress_base + off, len) == 0);
        if (!ok) {
            return;
        }
    }
}

static void test_stress() {
    std::random_device seed_randomness;
    std::vector<std::thread> th;
    for (int i = 0; i != args.nthreads; ++i) {
        th.emplace_back(stress_thread, i, seed_randomness());
    }
    for (auto& t : th) {
        t.join();
    }
}


int main(int argc, char* argv[]) {
    args = io61_args("D:j:n:#").set_nthreads(4)
        .set_noperations(10'000)
        .parse(argc, argv);
    if (args.input_files.size() < 1 || args.input_files.size() > 2
        || args.input_files[0] == nullptr) {
        args.usage();
        exit(1);
    }
    std::string test = args.input_files[0];
    const char* filename = args.input_files.size() > 1 ? args.input_files[1] : "accounts.fdb";
    f = io61_open_check(filename, O_RDWR);

    double start_time = monotonic_timestamp();
    if (test == "exclude") {
        test_exclude();
    } else if (test == "disjoint") {
        test_disjoint();
    } else if (test == "wait") {
        test_wait();
    } else if (test == "stress") {
        test_stress();
    } else if (test == "stressfar") {
        stress_base = off_t(1) << 30;
        test_stress();
    } else {
        fprintf(stderr, "ftxlocktest: unknown test `%s`\n", test.c_str());
        exit(1);
    }
    double end_time = monotonic_timestamp();
    io61_close(f);

    struct rusage usage;
    int r = getrusage(RUSAGE_SELF, &usage);
    assert(r == 0);
    fprintf(stderr, "ftxlocktest %s: %d.%06ds CPU time, %.6fs real time\n",
            test.c_str(), (int) usage.ru_utime.tv_sec, (int) usage.ru_utime.tv_usec,
            end_time - start_time);
    if (nerrors != 0) {
        fprintf(stderr, "ftxlocktest %s: FAILED\n", test.c_str());
        exit(1);
    }
}

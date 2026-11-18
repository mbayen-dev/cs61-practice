#include "iotest.hh"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>

// iotest.cc
//    Implementation of `io61_tester`.
//    You shouldn’t need to read this, but do read iotest.hh.
//
//    `run` forks a child process that runs `bash -c COMMAND` in its own
//    process group, with standard input from `/dev/null` and standard output
//    and error redirected to `stdout` and `stderr` in the run directory.
//    `PATH` starts with `bin`, which links to the IO61 programs.
//
//    The tester measures the command's elapsed time itself. `wait4` reports
//    the command's CPU time and maximum memory use, including all the
//    processes it ran, such as the processes in a pipeline.

namespace fs = std::filesystem;

namespace {

io61_tester* current_tester = nullptr;

double now() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// Closes every file descriptor above 2
void close_extra_fds() {
    long max = sysconf(_SC_OPEN_MAX);
    if (max < 0 || max > 4096) {
        max = 4096;
    }
    for (int fd = 3; fd < max; ++fd) {
        close(fd);
    }
}

// Signal handler for SIGALRM. It does nothing, but receiving the signal
// interrupts `wait4`.
void wake(int) {
}

// Pseudorandom number generator whose output is the same on every machine
struct splitmix64 {
    uint64_t state;
    explicit splitmix64(uint64_t seed)
        : state(seed) {
    }
    uint64_t operator()() {
        uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
};

// Account databases and ledgers

constexpr size_t account_size = 16;    // size of an account line
constexpr size_t max_name_size = 7;    // maximum account name length

struct account_line {
    std::string name;
    long amount;
};

// parse_account_line(line, al)
//    Parses a database or ledger line, such as `Alice    1000\n` or
//    `Bob       -87\n`, into `al`. Returns an error message, or an empty
//    string if the line is well formed.
std::string parse_account_line(std::string_view line, account_line& al) {
    if (line.size() != account_size || line.back() != '\n') {
        return "bad line length " + std::to_string(line.size());
    }
    // The line ends in `\n`, so these loops stop before its end
    size_t pos = 0;
    while (isalnum((unsigned char) line[pos])) {
        ++pos;
    }
    if (pos == 0 || line[pos] != ' ') {
        return "invalid account format";
    } else if (pos > max_name_size) {
        return "bad account name length " + std::to_string(pos);
    }
    al.name = line.substr(0, pos);
    while (line[pos] == ' ') {
        ++pos;
    }
    size_t num = pos;
    if (line[pos] == '+' || line[pos] == '-') {
        ++pos;
    }
    if (!isdigit((unsigned char) line[pos])) {
        return "invalid account format";
    }
    while (isdigit((unsigned char) line[pos])) {
        ++pos;
    }
    if (pos != line.size() - 1) {
        return "invalid account format";
    }
    al.amount = strtol(std::string(line.substr(num, pos - num)).c_str(), nullptr, 10);
    return "";
}

struct account_db {
    std::map<std::string, long> balance;
    std::map<std::string, size_t> lineno;
    long total = 0;
};

// read_accounts(fname, text, db, errors)
//    Parses account database `text`, from file `fname`, into `db`,
//    appending any error messages to `errors`.
void read_accounts(std::string_view fname, const std::string& text,
                   account_db& db, std::vector<std::string>& errors) {
    size_t lineno = 1;
    for (size_t pos = 0; pos < text.size(); ++lineno) {
        size_t end = std::min(text.find('\n', pos), text.size() - 1) + 1;
        std::string_view line(&text[pos], end - pos);
        pos = end;
        std::string where = std::string(fname) + ":" + std::to_string(lineno) + ": ";
        account_line al;
        if (std::string err = parse_account_line(line, al); !err.empty()) {
            errors.push_back(where + err);
        } else if (db.balance.contains(al.name)) {
            errors.push_back(where + "account `" + al.name + "` reused");
        } else {
            db.balance[al.name] = al.amount;
            db.lineno[al.name] = lineno;
            db.total += al.amount;
        }
    }
}

const char* color(FILE* f, const char* code) {
    const char* term = getenv("TERM");
    return isatty(fileno(f)) && term && strcmp(term, "dumb") != 0 ? code : "";
}

}


io61_tester::io61_tester(int argc, char* argv[]) {
    name_ = fs::path(argv[0]).filename().string();
    int opt;
    while ((opt = getopt(argc, argv, "d:")) != -1) {
        if (opt != 'd') {
            fprintf(::stderr, "Usage: %s [-d RUNDIR]\n", name_.c_str());
            exit(1);
        }
        run_dir_ = fs::absolute(optarg).string();
        keep_run_dir_ = true;
    }
    if (optind != argc) {
        fprintf(::stderr, "Usage: %s [-d RUNDIR]\n", name_.c_str());
        exit(1);
    }
    test_dir_ = fs::current_path().string();
    // In Docker, writing to the pset directory (shared with the host) is
    // very slow, so test files go in /tmp
    std::string out_dir = test_dir_ + "/out";
    if (access("/usr/bin/cs61-docker-version", F_OK) == 0) {
        out_dir = "/tmp/cs61-iotest";
    }
    current_tester = this;
    signal(SIGABRT, abort_handler);
    std::error_code ec;
    if (keep_run_dir_) {
        if (!fs::is_directory(run_dir_)) {
            fprintf(::stderr, "%s: %s: No such directory\n", name_.c_str(), run_dir_.c_str());
            exit(1);
        }
        return;
    }
    run_dir_ = out_dir + "/" + name_ + "-" + std::to_string(getpid());
    fs::remove_all(run_dir_, ec);
    fs::create_directories(run_dir_, ec);
    if (ec) {
        fprintf(::stderr, "iotest: cannot create %s: %s\n", run_dir_.c_str(), ec.message().c_str());
        exit(1);
    }
}

io61_tester::~io61_tester() {
    if (!keep_run_dir_) {
        std::error_code ec;
        fs::remove_all(run_dir_, ec);
    }
    current_tester = nullptr;
}


void io61_tester::write_file(std::string_view name, std::string_view contents) {
    std::string path = run_dir_ + "/" + std::string(name);
    unlink(path.c_str());
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f.write(contents.data(), contents.size());
    if (!f) {
        fail("cannot write " + path);
    }
    input_size_ += contents.size();
}

void io61_tester::accounts_file(std::string_view name, size_t naccounts,
                                unsigned seed) {
    if (started_) {
        fail("input file created after `run`");
    }
    splitmix64 rng((uint64_t(seed) << 8) | uint64_t('a'));
    std::string text;
    text.reserve(naccounts * account_size);
    for (size_t i = 0; i != naccounts; ++i) {
        // Each name is `i` in base 26, written as a capital letter followed
        // by four lowercase letters
        char aname[6];
        size_t x = i;
        for (int j = 4; j >= 0; --j) {
            aname[j] = (j == 0 ? 'A' : 'a') + x % 26;
            x /= 26;
        }
        aname[5] = '\0';
        char line[account_size + 1];
        snprintf(line, sizeof(line), "%-7s %7d\n", aname, int(rng() % 10001));
        text += line;
    }
    write_file(name, text);
}

void io61_tester::set_time_limit(double limit) {
    time_limit_ = limit;
}

void io61_tester::set_output_limit(size_t limit) {
    output_limit_ = limit;
}


void io61_tester::run(std::string_view command) {
    if (started_) {
        fail("`run` called twice");
    }
    started_ = true;
    command_ = command;
    const char* s = getenv("STRACE");
    strace_ = s && *s && strcmp(s, "0") != 0;
    timing_ = execute();
}

// collect_traces()
//    Moves `strace` output from the run directory to the test directory,
//    replacing any older output there.
void io61_tester::collect_traces() {
    // `strace.out` or `strace.PID.out`
    auto is_trace = [](const std::string& name) {
        if (name == "strace.out") {
            return true;
        }
        return name.size() > 11 && name.starts_with("strace.")
            && name.ends_with(".out")
            && std::all_of(name.begin() + 7, name.end() - 4, isdigit);
    };
    std::error_code ec;
    for (auto& e : fs::directory_iterator(test_dir_, ec)) {
        if (is_trace(e.path().filename().string())) {
            fs::remove(e.path(), ec);
        }
    }
    std::string names;
    for (auto& e : fs::directory_iterator(run_dir_, ec)) {
        std::string name = e.path().filename().string();
        if (is_trace(name)) {
            std::string dest = test_dir_ + "/" + name;
            fs::rename(e.path(), dest, ec);
            if (ec) {
                fs::copy_file(e.path(), dest, fs::copy_options::overwrite_existing, ec);
            }
            names += (names.empty() ? "" : ", ") + name;
        }
    }
    fprintf(::stderr, "%s: strace output in %s\n", name_.c_str(),
            names.empty() ? "(none)" : names.c_str());
}

// execute()
//    Runs the command and returns its timing. If `strace_` is true, the
//    programs run under `strace`, and their output moves to the test
//    directory. Fails the test if the command fails.
io61_tester::timing io61_tester::execute() {
    std::string path_env = test_dir_ + "/bin:"
        + (getenv("PATH") ? getenv("PATH") : "/usr/bin:/bin");
    size_t output_limit = output_limit_;
    if (output_limit == 0) {
        output_limit = std::max(size_t(16) << 20, 4 * input_size_);
    }

    int outfd = open((run_dir_ + "/stdout").c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
    int errfd = open((run_dir_ + "/stderr").c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
    int infd = open("/dev/null", O_RDONLY | O_CLOEXEC);
    if (outfd < 0 || errfd < 0 || infd < 0) {
        fail("cannot open files in " + run_dir_);
    }

    fflush(::stdout);
    fflush(::stderr);
    double start_time = now();
    pid_t child = fork();
    if (child < 0) {
        fail("cannot fork");
    } else if (child == 0) {
        setpgid(0, 0);
        for (int sig : { SIGINT, SIGQUIT, SIGPIPE, SIGCHLD, SIGTERM,
                         SIGALRM, SIGXFSZ, SIGABRT }) {
            signal(sig, SIG_DFL);
        }
        // A process that writes too much to any file gets SIGXFSZ
        struct rlimit rl = { rlim_t(output_limit), rlim_t(output_limit) };
        setrlimit(RLIMIT_FSIZE, &rl);
        if (chdir(run_dir_.c_str()) < 0) {
            _exit(126);
        }
        setenv("PATH", path_env.c_str(), 1);
        if (!strace_) {
            unsetenv("STRACE");
        }
        dup2(infd, STDIN_FILENO);
        dup2(outfd, STDOUT_FILENO);
        dup2(errfd, STDERR_FILENO);
        close_extra_fds();
        execlp("bash", "bash", "-o", "pipefail", "-c", command_.c_str(), nullptr);
        fprintf(::stderr, "iotest: cannot run bash: %s\n", strerror(errno));
        _exit(127);
    }
    setpgid(child, child);
    close(outfd);
    close(errfd);
    close(infd);

    // Wait for the command to exit. SIGALRM, which arrives every 10ms
    // after the time limit, interrupts `wait4` so the tester can kill the
    // command.
    struct sigaction sa = {};
    sa.sa_handler = wake;
    sigaction(SIGALRM, &sa, nullptr);
    struct itimerval timer = {};
    timer.it_value.tv_sec = time_t(time_limit_);
    timer.it_value.tv_usec = suseconds_t((time_limit_ - time_t(time_limit_)) * 1e6) + 1;
    timer.it_interval.tv_usec = 10000;
    setitimer(ITIMER_REAL, &timer, nullptr);
    int status;
    struct rusage ru;
    while (wait4(child, &status, 0, &ru) < 0) {
        if (errno == EINTR && now() - start_time >= time_limit_) {
            kill(-child, SIGKILL);
            if (strace_) {
                collect_traces();
            }
            fail("command did not exit within the time limit");
        } else if (errno != EINTR) {
            fail("lost track of command");
        }
    }
    double end_time = now();
    struct itimerval no_timer = {};
    setitimer(ITIMER_REAL, &no_timer, nullptr);
    if (strace_) {
        collect_traces();
    }
    timing t;
    t.time = end_time - start_time;
    t.utime = ru.ru_utime.tv_sec + ru.ru_utime.tv_usec * 1e-6;
    t.stime = ru.ru_stime.tv_sec + ru.ru_stime.tv_usec * 1e-6;
#ifdef __APPLE__
    t.maxrss = ru.ru_maxrss / 1024;  // macOS reports bytes, not KiB
#else
    t.maxrss = ru.ru_maxrss;
#endif
    // Kill any processes the command left behind
    kill(-child, SIGKILL);

    // Check for failure
    int exit_status = WIFEXITED(status) ? WEXITSTATUS(status) : 0;
    // `bash` reports a signal that killed a command as status 128 + signal
    int sig = 0;
    if (WIFSIGNALED(status)) {
        sig = WTERMSIG(status);
    } else if (exit_status > 128 && exit_status < 128 + NSIG) {
        sig = exit_status - 128;
    }
    if (sig == SIGXFSZ) {
        fail("command wrote more than " + std::to_string(output_limit)
             + " bytes to a file");
    } else if (sig != 0) {
        fail("command terminated by signal: " + std::string(strsignal(sig)));
    } else if (exit_status != 0) {
        fail("command exited with status " + std::to_string(exit_status));
    }
    std::string err = stderr();
    if (err.find("Sanitizer") != std::string::npos
        || err.find("runtime error:") != std::string::npos) {
        fail("sanitizer reported an error");
    }

    return t;
}


void io61_tester::report_timing() {
    if (!started_) {
        fail("`report_timing` called before `run`");
    }
    int trials = 1;
    if (const char* s = getenv("TRIALS"); s && atoi(s) > 0) {
        trials = atoi(s);
    }
    // Time new runs, since the first run's output files didn't exist yet.
    // Only the first run is traced.
    strace_ = false;
    std::vector<timing> yours;
    for (int i = 0; i != trials; ++i) {
        yours.push_back(execute());
    }
    auto median = [](std::vector<timing>& v) {
        std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.time < b.time; });
        return v[v.size() / 2];
    };
    timing y = median(yours);
    printf("%s: %s%.4fs real time%s, %.4fs CPU time (%.0f MiB)\n",
           name_.c_str(), color(::stdout, "\033[1;36m"), y.time,
           color(::stdout, "\033[m"), y.utime + y.stime, y.maxrss / 1024.0);
    fflush(::stdout);
}


std::string io61_tester::stdout() const {
    return file_contents("stdout");
}

std::string io61_tester::stderr() const {
    return file_contents("stderr");
}

double io61_tester::elapsed() const {
    return timing_.time;
}

double io61_tester::cpu_time() const {
    return timing_.utime + timing_.stime;
}

std::string io61_tester::file_contents(std::string_view name) const {
    std::ifstream f(run_dir_ + "/" + std::string(name), std::ios::binary);
    std::ostringstream buf;
    buf << f.rdbuf();
    return buf.str();
}


void io61_tester::check_accounts(std::string_view original,
                                 std::string_view modified,
                                 std::string_view ledger) {
    if (!started_) {
        fail("`check_accounts` called before `run`");
    }
    std::string orig_name(original), mod_name(modified), ledger_name(ledger);
    std::vector<std::string> errors;
    account_db orig, mod;
    read_accounts(orig_name, file_contents(orig_name), orig, errors);
    read_accounts(mod_name, file_contents(mod_name), mod, errors);
    if (orig.balance.empty()) {
        errors.push_back(orig_name + ": no accounts");
    }

    // Apply the ledger’s transfers to `orig`
    if (!ledger.empty()) {
        std::string text = file_contents(ledger_name);
        long ledger_total = 0;
        std::map<std::string, bool> too_low;
        size_t lineno = 1;
        for (size_t pos = 0; pos < text.size(); ++lineno) {
            size_t end = std::min(text.find('\n', pos), text.size() - 1) + 1;
            std::string_view line(&text[pos], end - pos);
            pos = end;
            std::string where = ledger_name + ":" + std::to_string(lineno) + ": ";
            account_line al;
            if (std::string err = parse_account_line(line, al); !err.empty()) {
                errors.push_back(where + err);
                continue;
            }
            auto it = orig.balance.find(al.name);
            if (it == orig.balance.end()) {
                errors.push_back(where + "ledger account `" + al.name + "` not in " + orig_name);
                continue;
            }
            it->second += al.amount;
            ledger_total += al.amount;
            if (it->second < 0 && !too_low[al.name]) {
                errors.push_back(where + "ledger takes `" + al.name + "` balance below 0");
                too_low[al.name] = true;
            }
        }
        if (ledger_total != 0) {
            errors.push_back(ledger_name + ": ledger does not preserve overall balance");
        }
    }

    // Compare the databases
    for (auto& [name, balance] : orig.balance) {
        auto it = mod.balance.find(name);
        if (it == mod.balance.end()) {
            errors.push_back(orig_name + ":" + std::to_string(orig.lineno[name])
                             + ": account `" + name + "` not in " + mod_name);
        } else if (!ledger.empty() && it->second != balance) {
            errors.push_back(mod_name + ":" + std::to_string(mod.lineno[name])
                             + ": account `" + name + "` has balance "
                             + std::to_string(it->second) + ", but "
                             + ledger_name + " says " + std::to_string(balance));
        }
    }
    for (auto& [name, balance] : mod.balance) {
        if (!orig.balance.contains(name)) {
            errors.push_back(mod_name + ":" + std::to_string(mod.lineno[name])
                             + ": account `" + name + "` not in " + orig_name);
        }
    }
    if (mod.total != orig.total) {
        errors.push_back(mod_name + ": incorrect exchange total "
                         + std::to_string(mod.total) + ", expected "
                         + std::to_string(orig.total));
    }

    if (!errors.empty()) {
        std::string description = mod_name + (ledger.empty() ? "" : " or " + ledger_name)
            + " is incorrect";
        for (size_t i = 0; i != errors.size() && i != 10; ++i) {
            description += "\n  " + errors[i];
        }
        if (errors.size() > 10) {
            description += "\n  (" + std::to_string(errors.size() - 10) + " more errors)";
        }
        fail(description);
    }
}


// Failure reporting

// print_context()
//    Prints the command and the beginning of its output to stderr.
void io61_tester::print_context() const {
    if (!started_) {
        return;
    }
    fprintf(::stderr, "--- command\n%s\n", command_.c_str());
    for (const char* name : { "stdout", "stderr" }) {
        // Show at most 20 lines and 2000 characters
        std::string text = file_contents(name);
        size_t end = 0;
        for (int line = 0; line != 20 && end < text.size(); ++line) {
            end = std::min(text.find('\n', end), text.size() - 1) + 1;
        }
        end = std::min(end, size_t(2000));
        if (end < text.size()) {
            text.resize(end);
            text += "...";
        }
        if (!text.empty() && text.back() != '\n') {
            text += '\n';
        }
        // Replace control characters, since output may be binary
        for (auto& ch : text) {
            if ((unsigned char) ch < 32 && ch != '\n' && ch != '\t') {
                ch = '?';
            }
        }
        fprintf(::stderr, "--- %s%s\n%s", name, text.empty() ? " (empty)" : "",
                text.c_str());
    }
    if (!keep_run_dir_) {
        fprintf(::stderr, "(Run with `-d DIR` to keep the command's files.)\n");
    }
}

void io61_tester::fail(const std::string& description) {
    fprintf(::stderr, "%s%s FAILED: %s%s\n", color(::stderr, "\033[1;31m"),
            name_.c_str(), description.c_str(), color(::stderr, "\033[m"));
    print_context();
    if (!keep_run_dir_) {
        std::error_code ec;
        fs::remove_all(run_dir_, ec);
    }
    exit(1);
}

// abort_handler(signo)
//    Called when an `assert` fails. Prints context and cleans up.
void io61_tester::abort_handler(int) {
    signal(SIGABRT, SIG_DFL);
    if (io61_tester* t = current_tester) {
        current_tester = nullptr;
        t->print_context();
        if (!t->keep_run_dir_) {
            std::error_code ec;
            fs::remove_all(t->run_dir_, ec);
        }
    }
    raise(SIGABRT);
}

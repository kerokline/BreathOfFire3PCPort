// mmap_trace: every mmap, mremap and brk a process tree makes, with its
// arguments, its result and who called it - strace -f -e trace=mmap,mremap,brk's
// facts where strace is not installed and there is no root (the WSL; stage C,
// WC0-p, R1 of docs/wide-image-stage-c.md section 4). Linux x86-64 only.
//
// How: the tracer forks the program with PTRACE_TRACEME and a seccomp filter
// that returns SECCOMP_RET_TRACE for mmap, mremap and brk alone (strace's
// --seccomp-bpf), so the tracer stops on those system calls only, from every
// thread and child (PTRACE_O_TRACECLONE, FORK, VFORK), whatever made them: the
// C library's wrapper, a raw `syscall` in a driver, or JIT code. At the seccomp
// stop it reads the arguments (PTRACE_GET_SYSCALL_INFO, Linux 5.3), steps to the
// system call's exit for the result, and goes on.
//
// Each call is a line; a file mapping names its file (/proc/TID/fd). A call is
// marked LOW when it asks for MAP_32BIT, or gives a hint or fixed address below
// 4 GB, or its result lies below 4 GB (for brk: the break); a LOW line names
// the module of the calling instruction (rip) and the caller - the first word
// from rsp up that lies in executable code of another module - read from
// /proc/TID/maps at the stop.
//
//   cc -O2 -o mmap_trace tools/platform_probe/mmap_trace.c
//   mmap_trace -o LOG [-q] -- PROGRAM ARGS...
//
// -q writes LOW lines only (and the counts at the end). SIGTERM, SIGINT and
// SIGHUP sent to the tracer are passed to the program's first process; the
// program dies with the tracer (PTRACE_O_EXITKILL). What it can miss: nothing
// a process of the tree maps by mmap or mremap; it does not see mappings the
// kernel makes itself (execve's image and stack, the vDSO), shmat, or io_uring
// rings, and a process outside the tree (a server the program talks to).
#define _GNU_SOURCE
#include <errno.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/ptrace.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef MAP_32BIT
#define MAP_32BIT 0x40
#endif

static FILE* g_log;
static int g_quiet;
static pid_t g_child;
static volatile sig_atomic_t g_pass_sig;
static struct timespec g_t0;
static unsigned long g_calls, g_low;

static double Ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - g_t0.tv_sec) * 1e3 + (t.tv_nsec - g_t0.tv_nsec) / 1e6;
}

static void OnSignal(int sig) { g_pass_sig = sig; }

// The mapping of /proc/TID/maps holding `a`: "path+offset" (or [anon]) into
// `out`, or "?"; its path alone into `name` and whether it is executable.
static void ModuleOf(pid_t tid, uint64_t a, char* out, size_t n, char* name_out, size_t nn, int* exec) {
    snprintf(out, n, "?");
    if (name_out) *name_out = 0;
    if (exec) *exec = 0;
    char path[64];
    snprintf(path, sizeof path, "/proc/%d/maps", tid);
    FILE* f = fopen(path, "r");
    if (!f) return;
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        unsigned long long lo, hi, off;
        char perms[8], dev[16];
        unsigned long inode;
        int used = 0;
        if (sscanf(line, "%llx-%llx %7s %llx %15s %lu %n", &lo, &hi, perms, &off, dev, &inode, &used) < 6) continue;
        if (a < lo || a >= hi) continue;
        char* name = line + used;
        name[strcspn(name, "\n")] = 0;
        snprintf(out, n, "%s+0x%llx", *name ? name : "[anon]", (unsigned long long)(a - lo + off));
        if (name_out) snprintf(name_out, nn, "%s", *name ? name : "[anon]");
        if (exec) *exec = perms[2] == 'x';
        break;
    }
    fclose(f);
}

struct Pending {
    pid_t tid;
    struct __ptrace_syscall_info in;
    int used;
};
#define kMaxPending 4096
static struct Pending g_pending[kMaxPending];

static struct Pending* Slot(pid_t tid, int make) {
    for (int i = 0; i < kMaxPending; ++i)
        if (g_pending[i].used && g_pending[i].tid == tid) return &g_pending[i];
    if (!make) return NULL;
    for (int i = 0; i < kMaxPending; ++i)
        if (!g_pending[i].used) {
            g_pending[i].used = 1;
            g_pending[i].tid = tid;
            return &g_pending[i];
        }
    return NULL;
}

static void Report(pid_t tid, const struct __ptrace_syscall_info* in, int64_t rval, int is_error) {
    const uint64_t* a = (const uint64_t*)in->seccomp.args;
    const int nr = (int)in->seccomp.nr;
    const uint64_t k4G = 0x100000000ull;
    int low = 0;
    char what[256];
    if (nr == SYS_mmap) {
        low = (a[3] & MAP_32BIT) || (a[0] && a[0] < k4G) || (!is_error && (uint64_t)rval < k4G);
        snprintf(what, sizeof what, "mmap(0x%llx, 0x%llx, prot 0x%llx, flags 0x%llx%s%s, fd %lld, off 0x%llx)",
                 (unsigned long long)a[0], (unsigned long long)a[1], (unsigned long long)a[2], (unsigned long long)a[3],
                 (a[3] & MAP_32BIT) ? " MAP_32BIT" : "", (a[3] & MAP_FIXED) ? " MAP_FIXED" : "", (long long)(int)a[4],
                 (unsigned long long)a[5]);
    } else if (nr == SYS_brk) {
        low = !is_error && (uint64_t)rval < k4G;
        snprintf(what, sizeof what, "brk(0x%llx)", (unsigned long long)a[0]);
    } else {
        low = ((a[3] & MREMAP_FIXED) && a[4] < k4G) || (!is_error && (uint64_t)rval < k4G);
        snprintf(what, sizeof what, "mremap(0x%llx, 0x%llx, 0x%llx, flags 0x%llx, new 0x%llx)", (unsigned long long)a[0],
                 (unsigned long long)a[1], (unsigned long long)a[2], (unsigned long long)a[3], (unsigned long long)a[4]);
    }
    ++g_calls;
    if (low) ++g_low;
    if (g_quiet && !low) return;
    char res[64];
    if (is_error)
        snprintf(res, sizeof res, "-%lld (%s)", (long long)-rval, strerror((int)-rval));
    else
        snprintf(res, sizeof res, "0x%llx", (unsigned long long)rval);
    fprintf(g_log, "%10.1f %6d %s %s = %s", Ms(), tid, low ? "LOW" : "   ", what, res);
    if (nr == SYS_mmap && (int)a[4] >= 0) {   // the file mapped, by its descriptor
        char fd_path[64], file[512];
        snprintf(fd_path, sizeof fd_path, "/proc/%d/fd/%d", tid, (int)a[4]);
        const ssize_t got = readlink(fd_path, file, sizeof file - 1);
        if (got > 0) file[got] = 0, fprintf(g_log, "  file %s", file);
    }
    if (low) {
        // The calling instruction's module, then the caller: the first of the
        // 64 words from rsp up that lies in executable code of another module
        // (a C library wrapper keeps registers on the stack above its return).
        char m_ip[512], ip_name[400], m_ret[600] = "?", name[400];
        int exec = 0;
        ModuleOf(tid, in->instruction_pointer, m_ip, sizeof m_ip, ip_name, sizeof ip_name, &exec);
        for (int k = 0; k < 64; ++k) {
            errno = 0;
            const long w = ptrace(PTRACE_PEEKDATA, tid, (void*)(uintptr_t)(in->stack_pointer + 8u * k), NULL);
            if (errno) break;
            char m[512];
            ModuleOf(tid, (uint64_t)w, m, sizeof m, name, sizeof name, &exec);
            if (exec && strcmp(name, ip_name) != 0) {
                snprintf(m_ret, sizeof m_ret, "%s (word %d)", m, k);
                break;
            }
        }
        fprintf(g_log, "  rip %s  caller %s", m_ip, m_ret);
    }
    fputc('\n', g_log);
}

int main(int argc, char** argv) {
    const char* out = NULL;
    int i = 1;
    for (; i < argc; ++i) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
        else if (!strcmp(argv[i], "-q")) g_quiet = 1;
        else if (!strcmp(argv[i], "--")) { ++i; break; }
        else break;
    }
    if (!out || i >= argc) {
        fprintf(stderr, "usage: mmap_trace -o LOG [-q] -- PROGRAM ARGS...\n");
        return 2;
    }
    g_log = fopen(out, "w");
    if (!g_log) {
        perror(out);
        return 2;
    }
    setvbuf(g_log, NULL, _IOLBF, 0);
    clock_gettime(CLOCK_MONOTONIC, &g_t0);

    g_child = fork();
    if (g_child < 0) return perror("fork"), 2;
    if (g_child == 0) {
        struct sock_filter f[] = {
            BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, arch)),
            BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, AUDIT_ARCH_X86_64, 1, 0),
            BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
            BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
            BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_mmap, 3, 0),
            BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_mremap, 2, 0),
            BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_brk, 1, 0),
            BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
            BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_TRACE),
        };
        struct sock_fprog prog = {(unsigned short)(sizeof f / sizeof f[0]), f};
        if (ptrace(PTRACE_TRACEME, 0, NULL, NULL) != 0) _exit(126);
        raise(SIGSTOP);
        if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0) _exit(126);
        if (syscall(SYS_seccomp, SECCOMP_SET_MODE_FILTER, 0, &prog) != 0) _exit(126);
        execvp(argv[i], argv + i);
        _exit(127);
    }
    int st;
    if (waitpid(g_child, &st, 0) != g_child || !WIFSTOPPED(st)) return fprintf(stderr, "mmap_trace: no first stop\n"), 2;
    ptrace(PTRACE_SETOPTIONS, g_child, NULL,
           (void*)(long)(PTRACE_O_TRACESECCOMP | PTRACE_O_TRACECLONE | PTRACE_O_TRACEFORK | PTRACE_O_TRACEVFORK |
                         PTRACE_O_TRACEEXEC | PTRACE_O_TRACESYSGOOD | PTRACE_O_EXITKILL));
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = OnSignal;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    ptrace(PTRACE_CONT, g_child, NULL, NULL);
    fprintf(g_log, "mmap_trace: pid %d: %s\n", g_child, argv[i]);

    // The tids seen stopped once: a new tracee's first SIGSTOP is the attach's.
    static unsigned char seen[(1u << 22) / 8];
    seen[g_child >> 3] |= 1u << (g_child & 7);
    int code = 0;
    for (;;) {
        if (g_pass_sig) {
            kill(g_child, g_pass_sig);
            g_pass_sig = 0;
        }
        const pid_t tid = waitpid(-1, &st, __WALL);
        if (tid < 0) {
            if (errno == EINTR) continue;
            break;   // ECHILD: no tracee left
        }
        if (WIFEXITED(st) || WIFSIGNALED(st)) {
            struct Pending* p = Slot(tid, 0);
            if (p) p->used = 0;
            if (tid == g_child) code = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
            continue;
        }
        const int first = tid >= 0 && tid < (1 << 22) && !(seen[tid >> 3] & (1u << (tid & 7)));
        if (first && tid < (1 << 22)) seen[tid >> 3] |= 1u << (tid & 7);
        if (!WIFSTOPPED(st)) continue;
        const int sig = WSTOPSIG(st), event = st >> 16;
        if (event == PTRACE_EVENT_SECCOMP) {
            struct Pending* p = Slot(tid, 1);
            if (p && ptrace(PTRACE_GET_SYSCALL_INFO, tid, (void*)sizeof p->in, &p->in) > 0 &&
                p->in.op == PTRACE_SYSCALL_INFO_SECCOMP) {
                ptrace(PTRACE_SYSCALL, tid, NULL, NULL);   // to the exit, for the result
            } else {
                if (p) p->used = 0;
                ptrace(PTRACE_CONT, tid, NULL, NULL);
            }
            continue;
        }
        if (sig == (SIGTRAP | 0x80)) {   // the system call's exit
            struct Pending* p = Slot(tid, 0);
            struct __ptrace_syscall_info o;
            if (p && ptrace(PTRACE_GET_SYSCALL_INFO, tid, (void*)sizeof o, &o) > 0 && o.op == PTRACE_SYSCALL_INFO_EXIT)
                Report(tid, &p->in, o.exit.rval, o.exit.is_error);
            if (p) p->used = 0;
            ptrace(PTRACE_CONT, tid, NULL, NULL);
            continue;
        }
        if (event == PTRACE_EVENT_CLONE || event == PTRACE_EVENT_FORK || event == PTRACE_EVENT_VFORK ||
            event == PTRACE_EVENT_EXEC || event == PTRACE_EVENT_STOP) {
            ptrace(PTRACE_CONT, tid, NULL, NULL);
            continue;
        }
        // A new tracee's first SIGSTOP is the attach's: swallowed. Any other
        // signal is the program's own: delivered.
        if (first && sig == SIGSTOP) {
            ptrace(PTRACE_CONT, tid, NULL, NULL);
            continue;
        }
        ptrace(PTRACE_CONT, tid, NULL, (void*)(long)sig);
    }
    fprintf(g_log, "mmap_trace: %lu mmap, mremap and brk calls, %lu LOW; the program's exit %d\n", g_calls, g_low, code);
    fclose(g_log);
    return code;
}

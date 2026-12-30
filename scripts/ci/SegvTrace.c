/* The Linux crash hunt (scripts/ci/ValidatorsDebug.sh, mode trace): preloaded into pluginval, it writes what a
   SIGSEGV hit to stderr before the process ends as it would have: the faulting address, the instruction pointer,
   the thread's name, whether that address is still mapped, and the stack as far as it can be walked. gdb slows the
   unload so much that the crash never comes under it.
   cc -shared -fPIC -O1 -g -o SegvTrace.so SegvTrace.c */
#define _GNU_SOURCE
#include <execinfo.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <ucontext.h>
#include <unistd.h>

static void say(const char* text) { (void) !write(2, text, strlen(text)); }

static int mapped(unsigned long address)
{
    FILE* maps = fopen("/proc/self/maps", "r");
    if (maps == NULL)
        return -1;
    char line[512];
    int found = 0;
    while (fgets(line, sizeof line, maps) != NULL)
    {
        unsigned long from = 0, to = 0;
        if (sscanf(line, "%lx-%lx", &from, &to) == 2 && address >= from && address < to)
        {
            say("  in: ");
            say(line);
            found = 1;
            break;
        }
    }
    fclose(maps);
    return found;
}

static void onSegv(int signal, siginfo_t* info, void* context)
{
    char text[256], name[17] = { 0 };
    prctl(PR_GET_NAME, name, 0, 0, 0);
    const unsigned long pc = (unsigned long) ((ucontext_t*) context)->uc_mcontext.gregs[REG_RIP];
    snprintf(text, sizeof text, "\n=== SegvTrace: signal %d at address %p, instruction %#lx, thread '%s' (%d)\n", signal,
             info->si_addr, pc, name, (int) gettid());
    say(text);
    say("instruction:\n");
    if (mapped(pc) == 0)
        say("  not mapped: code that was unloaded\n");
    say("address:\n");
    if (mapped((unsigned long) info->si_addr) == 0)
        say("  not mapped\n");
    void* frames[64];
    const int count = backtrace(frames, 64);
    say("stack:\n");
    backtrace_symbols_fd(frames, count, 2);
    say("=== SegvTrace end\n");
    struct sigaction plain;
    memset(&plain, 0, sizeof plain);
    plain.sa_handler = SIG_DFL;
    sigaction(signal, &plain, NULL);
    raise(signal);
}

__attribute__((constructor)) static void install(void)
{
    static char stack[65536];
    stack_t alternate = { .ss_sp = stack, .ss_size = sizeof stack, .ss_flags = 0 };
    sigaltstack(&alternate, NULL);
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_sigaction = onSegv;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigaction(SIGSEGV, &action, NULL);
    sigaction(SIGBUS, &action, NULL);
}

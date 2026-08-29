// init: the first user process, and the system's shell.
//
// In a bigger system these would be two programs. Here init *is* the shell,
// because there is no filesystem to load a second one from -- every program is
// baked into the kernel image and started by name.

#include "user.h"

static void banner(void)
{
    printf("\n");
    printf("  nanoOS shell. Type 'help' for commands.\n\n");
}

static void help(void)
{
    printf("  Commands:\n");
    printf("    help          this text\n");
    printf("    hello         run the hello program\n");
    printf("    count         run a counter (shows preemptive scheduling)\n");
    printf("    race          run two counters at once, interleaved\n");
    printf("    crash         run a program that violates memory protection\n");
    printf("    ps            list processes\n");
    printf("    mem           physical memory usage\n");
    printf("    uptime        ticks since boot (10 per second)\n");
    printf("    halt          power off\n");
}

// Start a program and wait for it to finish, like a shell running a command
// in the foreground.
static void run(const char *name)
{
    int pid = spawn(name);
    if (pid < 0) {
        printf("  no such program: %s\n", name);
        return;
    }

    int status = 0;
    wait(&status);
    if (status != 0)
        printf("  [%s exited with status %d]\n", name, status);
}

// Start a program without waiting -- it runs alongside us.
static int run_background(const char *name)
{
    int pid = spawn(name);
    if (pid < 0)
        printf("  no such program: %s\n", name);
    return pid;
}

static void mem(void)
{
    struct meminfo info;

    if (meminfo(&info) < 0) {
        printf("  meminfo failed\n");
        return;
    }

    uint64 used = info.total_pages - info.free_pages;
    printf("  page size: %d bytes\n", info.page_size);
    printf("  pages:  %d used, %d free, %d total\n",
           used, info.free_pages, info.total_pages);
    printf("  memory: %d KiB used, %d KiB free\n",
           used * info.page_size / 1024,
           info.free_pages * info.page_size / 1024);
}

// Two processes, both printing, neither yielding. If their output interleaves,
// the timer is genuinely preempting them -- which is the whole point.
static void race(void)
{
    printf("  starting two counters; watch them interleave\n\n");
    run_background("count");
    run_background("count");

    wait(NULL);
    wait(NULL);
    printf("\n  both finished\n");
}

int main(void)
{
    char line[128];

    banner();

    for (;;) {
        printf("$ ");

        if (gets(line, sizeof(line)) == 0 && line[0] == '\0') {
            continue;
        }

        if (line[0] == '\0')
            continue;
        else if (strcmp(line, "help") == 0)
            help();
        else if (strcmp(line, "ps") == 0)
            ps();
        else if (strcmp(line, "mem") == 0)
            mem();
        else if (strcmp(line, "uptime") == 0)
            printf("  %d ticks (%d seconds)\n", uptime(), uptime() / 10);
        else if (strcmp(line, "race") == 0)
            race();
        else if (strcmp(line, "halt") == 0)
            shutdown();
        else
            run(line);   // anything else: try it as a program name
    }
}

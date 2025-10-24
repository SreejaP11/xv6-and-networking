#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/syscall.h"

// Function to get syscall name based on index
const char* getSyscallName(int index) {
    switch (index) {
        case 1: return "fork";
        case 2: return "exit";
        case 3: return "wait";
        case 4: return "pipe";
        case 5: return "read";
        case 6: return "kill";
        case 7: return "exec";
        case 8: return "fstat";
        case 9: return "chdir";
        case 10: return "dup";
        case 11: return "getpid";
        case 12: return "sbrk";
        case 13: return "sleep";
        case 14: return "uptime";
        case 15: return "open";
        case 16: return "write";
        case 17: return "mknod";
        case 18: return "unlink";
        case 19: return "link";
        case 20: return "mkdir";
        case 21: return "close";
        case 22: return "waitx";
        case 23: return "getSysCount";
        // Add more syscalls if necessary based on syscall.h
        default: return "unknown";
    }
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        printf("Usage: syscount <mask> <command> [args]\n");
        exit(1);
    }

    int mask = atoi(argv[1]);
    int pid = fork();

    if (pid < 0) {
        printf("Fork failed!\n");
        exit(1);
    }

    if (pid == 0) {
        // Child: execute the command
        exec(argv[2], &argv[2]);
        printf("Exec failed!\n");
        exit(1);
    } else {
        // Parent: wait for the child to finish
        wait(0);  // Ignore the exit status of the child

        // After the child finishes, get the syscall count
        int count = getSysCount(mask);

        // Print the syscall count
        int syscall_idx = -1;
        for (int i = 0; i < 32; i++) {
            if ((mask & (1 << i)) != 0) {
                syscall_idx = i;
                break;
            }
        }

        // Print the result, assuming you know the syscall index from syscall.h
        if (syscall_idx >= 0) {
            const char *syscall_name = getSyscallName(syscall_idx);
            printf("PID %d called %s %d times\n", pid, syscall_name, count);
        } else {
            printf("Invalid syscall mask\n");
        }
    }

    exit(0);
}

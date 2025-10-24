#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
    int newTicketNum = settickets(2);
    if (newTicketNum == -1) {
        // changing tickets failed
        printf("could not change tickets to 2 for process with pid %d\n", getpid());
    } else {
        printf("Tickets successfully changed to 2 for process with pid %d\n", getpid());
    }

    // Continue the rest of the program logic here
    exit(0);
}

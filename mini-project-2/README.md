[![Review Assignment Due Date](https://classroom.github.com/assets/deadline-readme-button-22041afd0340ce965d47ae6ef1cefeee28c7c493a6346c4f15d667ab976d596c.svg)](https://classroom.github.com/a/JsZCPDRN)
# Intro to Xv6
OSN Monsoon 2024 mini project 2

## XV6

### System Calls
1. Gotta count ‘em all - getSysCount
- Introduced a new system call, getSysCount, which counts the number of times a specific system call is invoked by a process. The system call to be counted is determined by a mask provided as an argument through a new user-level program, syscount. The syscount program runs a command with arguments and tracks the number of invocations of a specific system call during the execution of that command.
- Tracking System Call Counts: A syscall_count array of size 32 is added to the proc structure in proc.h to store the count of each system call invoked by the process. Each index of the array corresponds to a specific system call, and the array is updated every time a system call is invoked by the process.
- Modifications in syscall.c: The syscall function, which handles the invocation of system calls, is modified to increment the corresponding entry in the syscall_count array each time a system call is invoked. The system call number is extracted from the process's trapframe, and this number is used as an index to update the count in the array.
- Implementation of sys_getSysCount: A new system call, sys_getSysCount, is introduced in proc.c. This function retrieves the mask provided by the user, which specifies the system call to be counted. The function then checks which bit is set in the mask to determine the corresponding system call and returns its invocation count from the syscall_count array. If no valid bit is set, it returns -1.
- Inheriting Syscall Counts in Parent Processes: The wait system call in proc.c is modified to accumulate the system call counts of child processes. When a child process terminates, its syscall_count array is added to that of its parent process to ensure that the parent has the aggregate count of system calls made by both the parent and its children.
- User Program (syscount.c):
    - The user-level program syscount accepts two arguments: a bitmask representing the system call to be tracked and the command (with optional arguments) to be executed. It first forks a child process to execute the given command using exec. The parent process waits for the child to complete, then retrieves and prints the count of the specified system call using the getSysCount system call.
    - The program also includes logic to identify the system call being tracked based on the mask and prints the number of times that particular system call was invoked, along with its name and the process ID of the caller.
- Output Format: After the command completes, the output displays the process ID (PID) of the caller, the name of the system call, and the number of times it was invoked during the execution of the command in the following format:

    PID <pid> called <syscall_name> <n> times.

2. Wake me up when my timer ends - sigalarm, sigreturn
- This implementation introduces two system calls to the xv6 kernel: sigalarm and sigreturn, allowing a process to receive periodic notifications (alerts) based on the amount of CPU time it consumes.
- Struct Modifications (proc.h): Several fields are added to the proc struct to handle alarm functionality:
    - alarm_ticks: Stores the number of ticks (or time slices) before the alarm should trigger.
    - running_ticks: Keeps track of the number of ticks the process has consumed.
    - alarm_saved_trapframe: Saves the process’s state (trapframe) before the alarm handler is called, so it can be restored after the handler finishes.
    - signal_handler: Holds the address of the function (handler) to be executed when the alarm triggers.
    - in_signal_handler: Indicates whether the process is currently executing the signal handler.
- sigalarm System Call (sys_sigalarm in sysproc.c):
    - This system call configures the alarm by setting how many ticks (ticks) the process can run before the signal handler (handler) is invoked.
    - The process stores these parameters, which will be used to monitor the CPU time consumption.
- sigreturn System Call (sys_sigreturn in sysproc.c):
    - This system call is invoked at the end of the signal handler. It restores the process’s state (trapframe) to what it was before the handler was called, allowing the process to resume execution from where it left off.
    - The alarm state (in_signal_handler and running_ticks) is reset, and the trapframe is restored from the saved copy.
- Handling Timer Interrupts (trap.c):
    - In usertrap(), the handle_timer_interrupt() function is called when a timer interrupt occurs (indicating that a time slice has passed).
    - If the process is not already in the signal handler (in_signal_handler == 0), the function increments the running_ticks.
    - When the running_ticks match the alarm_ticks, the process’s current trapframe (representing its execution state) is saved, and the process is redirected to execute the signal handler (signal_handler).
    - The signal handler will be executed at this point, effectively interrupting the normal process flow.
- Signal Handling Logic (handle_timer_interrupt in trap.c):
    - This function is responsible for managing the signal handler execution when a timer interrupt occurs.
    - It saves the current state of the process in alarm_saved_trapframe, switches the execution to the signal handler by updating the program counter (epc), and marks the process as being inside the signal handler (in_signal_handler).
    
### Scheduling

Compilation with Different Schedulers:
- The Makefile was updated to allow different scheduling policies to be selected at compile time using the SCHEDULER macro. For instance:
    - make clean; make qemu SCHEDULER=LBS for Lottery-Based Scheduling.
    - make clean; make qemu SCHEDULER=MLFQ for Multi-Level Feedback Queue.
    - make clean; make qemu (defaulting to round-robin scheduling if no scheduler is specified).

### Report
#### Lottery-Based Scheduling
- Modification to Process Structure(proc.h): Added a new field "int tickets" to the struct proc in proc.h to store the number of lottery tickets a process holds. By default, each process starts with 1 ticket.
- Setting Tickets: Modified the allocproc() function in proc.c to initialize the tickets field to 1 when a process is created. Also, recorded the process creation time (ctime).
- System Call for Changing Tickets: Created a new system call settickets(int number) to allow a process to change its ticket count. The system call checks that the number of tickets is greater than 0 and assigns the new ticket count to the calling process.
- Added sys_settickets() in sysproc.c to handle the system call and an implementation in the user space (settickets.c).
- Lottery-Based Scheduling Algorithm:
    - Defined in the scheduler() function within a preprocessor directive (#ifdef LBS), ensuring it is only compiled when the LBS scheduling policy is selected at compile time.
    - Total Tickets Calculation: Loops over all runnable processes to calculate the total number of tickets.
    - Lottery Winner Selection: Generates a random number between 0 and the total number of tickets and uses it to determine the winning process by iterating through the processes again.
    - Tie-Breaker: If multiple processes have the same number of tickets, the process with the earliest arrival time (ctime) is selected as the winner.
    - Context Switch: The winning process is switched to the RUNNING state, and a context switch is performed.
- Preemptive Scheduling: The time slice for each process is one tick, making the scheduling preemptive.
- Forked Process Behavior: Child processes inherit the number of tickets from their parent, ensuring that ticket allocations persist across process creation.
- Testing with schedulertest.c: The test program schedulertest.c was modified to set different ticket values for I/O-bound and CPU-bound processes to validate the behavior of the LBS scheduler. CPU-bound processes are assigned more tickets, while I/O-bound processes receive fewer.

#### Multi-Level Feedback Queue
The implemented MLFQ scheduler uses four priority queues with different time slices for each queue. Processes are demoted if they exhaust their time slice and can be promoted via aging to prevent starvation. Interactive and I/O-bound processes retain responsiveness by re-entering their queue without demotion. Preemptive scheduling ensures that high-priority processes are always run first, and queue-specific runtime tracking provides detailed insights into each process's CPU usage.
- Priority Queues: The system has four priority queues (0-3), where queue 0 has the highest priority and queue 3 has the lowest. Processes in higher-priority queues (queues 0-2) are given shorter time slices and are more responsive, while processes in lower-priority queues (queue 3) are managed in a round-robin manner.
- Time Slices for Each Queue: Each queue has a different time slice based on its priority:
    - Queue 0: 1 tick
    - Queue 1: 4 ticks
    - Queue 2: 8 ticks
    - Queue 3: 16 ticks

    A "tick" refers to the clock interrupt timer, which governs process scheduling intervals.
- Modification in proc structure(proc.h): Added fields to store the current queue in which the process is, queue_ticks[4] i.e. array for stroing the ticks spent in a queue and the enter_time of process into queue.
- Process Initialization: 
    - When a process is created, it starts in the highest priority queue (queue 0) with the shortest time slice. 
    - This is defined in the allocproc function where a new process is initialized with enter_time as ticks and curr_queue as 0.
- Process Scheduling (Preemption):
    - The scheduler always picks the highest-priority runnable process.
    - If a process in a lower-priority queue is running and a higher-priority process becomes runnable, the current process is preempted.
    - The scheduler() function selects the process from the highest non-empty queue by checking the enter_time of processes.
- Process Promotion and Demotion: If a process completes its time slice in the current priority queue, it is demoted to the next lower queue, except for processes already in queue 3, which remain there. This behavior is implemented in trap.c.
- I/O-Bound Processes: If a process relinquishes the CPU voluntarily (e.g., for I/O operations), it retains its current priority and re-enters the queue from which it left. This ensures that interactive processes remain responsive.
- Aging (Preventing Starvation): To prevent starvation, priority boosting is implemented. Every 48 ticks, all processes are promoted to the highest-priority queue (queue 0). This aging mechanism is handled in the scheduler function of proc.c.
- Queue-Specific Runtime Accounting: For each queue, the time spent by a process in that queue is tracked using queue_ticks[]. This array keeps track of how much time a process has used in each of the four queues.
- Yielding CPU: If a process uses up its allocated time slice for its queue, it is preempted and the CPU is yielded to another process. This ensures that the MLFQ scheduler enforces time slices strictly.

#### Performance comparison between the default and 2 implemented scheduling policies with 1 CPU
- Round Robin scheduling policy
    - Average rtime 16,  wtime 163
- Lottery based scheduling
    - Average rtime 16,  wtime 169
- Multi-Level Feedback Queue 
    - Average rtime 16,  wtime 155

When we run schedulertest for LBS multiple times, the runtime is not differing much but waiting times are differing by large amounts sometimes. For other(RR, MLFQ), the runtimes and waiting times are more or less near.

#### Implications of Arrival Time in Lottery Scheduling:
- Adding arrival time as a tie-breaker ensures that when multiple processes have the same number of tickets, the process that arrived first gets priority. This can prevent newer processes from monopolizing CPU time. However, it introduces complexity and can lead to starvation of longer-running processes if not balanced. 
- If all processes have the same number of tickets, the system may resemble a first-come-first-serve (FCFS) scheduler for tie cases.
- One pitfall is that processes arriving first could hold the CPU for too long if no randomness is involved, leading to unfairness.

## Networking
### 1. XOXO 
#### Multiplayer Tic-Tac-Toe Game Implementation Using TCP

How to run?
- Go to networks/tcp directory.
- Open three terminals - one for server and two for clients(players).
- In the first terminal, run "gcc server.c". Then run "./a.out ip", where ip refers to the ip address passed as argument.
- In the other two terminals, run "gcc client.c". Then run "./a.out ip", where ip refers to the ip address passed as argument.

The implemented multiplayer Tic-Tac-Toe game allows two players to engage in a classic 3x3 grid game over a network. The server manages the game state, including the Tic-Tac-Toe board, player connections, and the game's flow, while each player connects through a client application. The game adheres to the standard rules of Tic-Tac-Toe, including turn-taking, win/draw conditions, and post-game options.

Components:
- Server:
    - The server is responsible for managing the game state and facilitating communication between the two players.
    - It listens for incoming client connections and waits for both players to indicate their readiness to play.
    - The server initializes the game board and informs each player of their respective symbols ('X' for Player 1 and 'O' for Player 2).
    - The server continuously checks for valid moves, updates the board, and determines win/draw conditions. After each turn, the server broadcasts the current state of the board to both players, along with a message indicating whose turn it is next.
    - When a player wins or the game ends in a draw, the server sends the final game state and the outcome message to both players.
- Clients:
    - Each client connects to the server and interacts with the player by receiving messages and sending player moves.
    - Upon connection, the client waits for instructions and updates from the server, such as the current board state and prompts for player input.
    - Clients enter the input i.e. move in the acceptable range (1-3 for rows and columns) in the format "x y" where x and y are the numbers, so that that the selected cell on the board is valid and empty before making a move. This handling is done by server.
    - Clients also receive post-game inquiries about whether the players wish to continue playing and respond accordingly.

Game Flow:
- Initialization:
    - The server initializes a socket and binds it to a specified port, waiting for player connections. Once both players are connected, it confirms their readiness to start the game.
- Gameplay:
    - Players take turns making moves by specifying the row and column of their desired position on the board. The server validates the move before updating the board.
    - The server checks for winning conditions or a draw after each move and communicates the results back to the clients.
- End of Game:
    - After a win or a draw, both players are prompted to decide whether they want to play again. If both agree, the server resets the board and starts a new game; otherwise, it closes the connections.

#### Multiplayer Tic-Tac-Toe Game Implementation Using UDP

How to run?
- Go to networks/udp directory.
- Open three terminals - one for server and two for clients(players).
- In the first terminal, run "gcc server.c". Then run "./a.out ip", where ip refers to the ip address passed as argument.
- In the other two terminals, run "gcc client.c". Then run "./a.out ip", where ip refers to the ip address passed as argument.

The UDP-based client-server application provided implements a multiplayer Tic-Tac-Toe game where two players connect to a server, take turns making moves, and communicate using the User Datagram Protocol (UDP). Here’s a description of the key components of the implementation:

Client-Side Implementation:

The client connects to the server using a UDP socket and communicates through message exchanges. It follows these main steps:
- Socket Creation: The client uses the socket() function to create a UDP socket. The server’s IP address is passed as a command-line argument and is set using inet_pton() for connection purposes. The server's port is fixed (8000) in the implementation.
- Communication with the Server: The client repeatedly receives messages from the server, checks if it's the player's turn, and waits for user input. If the server prompts the player to make a move (by sending "Your turn"), the client sends the player's move (row and column) back to the server. If the server asks whether the player is ready to play or continue after a match, the client sends the appropriate response. The client terminates gracefully if the game ends or the other player is not ready to play.
- Handling Input/Output: The client continuously listens for server messages using recvfrom() and sends user input or responses back to the server using sendto(). Depending on the game state, the client either provides the player with the option to play or continues with the next turn.

Server-Side Implementation:

The server acts as a coordinator for the game, facilitating communication between two players and managing game state. Here’s how the server works:
- Socket Creation and Binding: The server uses socket() to create a UDP socket, binds it to a specific port (8000), and listens for incoming connections. It accepts connections from two players and stores their details (IP address and port).
- Game Setup and Flow: After both players are connected, the server asks each player if they are ready to play. Once both players confirm, the game starts. The server initializes the Tic-Tac-Toe board and alternates turns between Player 1 and Player 2. Each player is prompted to make a move, and the server validates the move to ensure it is legal (within bounds and on an empty spot).
- Game Logic: The server checks for a win or draw condition after each move. If a player wins or the game results in a draw, it notifies both players and ends the game. The server sends updated board states to both players after every move and tracks the current player's turn.
- Board Display: The server maintains the Tic-Tac-Toe board as a 2D array and formats it into a readable string representation. This board is sent to both players after every valid move, allowing them to track the game's progress.
- Game End and Replay: If one player wins, the server announces the result to both players. After a game ends, the server asks players if they want to play again. If both players agree, the game restarts; otherwise, the server terminates the session.

### 2. Fake it till you make it
#### UDP-based TCP Functionality Implementation Description

This implementation aims to simulate some key features of TCP using UDP, such as data sequencing, acknowledgements, and retransmissions. The focus is on reliable data transfer despite using an unreliable protocol like UDP, which lacks built-in reliability mechanisms.
- Data Sequencing: 
    - The sender divides the data (in this case, a text message) into smaller chunks for transmission. Each chunk has a fixed size (CHUNK_SIZE, set to 64 bytes) and is labeled with a sequence number. The sender attaches metadata to each packet, including:
        - Packet Type: Either a data packet (PACKET_TYPE_DATA) or an acknowledgement (PACKET_TYPE_ACK).
        - Sequence Number: Indicates the order of the chunk in the overall message.
        - Total Chunks: The total number of chunks being sent in the message.
        - Chunk Size: The size of the data in the packet.
    - On the receiver side, the received chunks are reassembled in the correct order according to their sequence numbers. The receiver aggregates all chunks once all are received and displays the reconstructed message.
- Acknowledgements and Retransmissions
    - Each time the receiver gets a chunk of data, it sends back an ACK packet to the sender. The ACK contains the sequence number of the received chunk, allowing the sender to keep track of which chunks were successfully delivered.
    - To ensure reliable transmission, the sender starts a timer for each chunk after sending it. If no ACK is received within a certain timeout period (0.1 seconds in this implementation), the sender will retransmit the chunk. The process repeats until all chunks are acknowledged or the maximum number of retransmission attempts (MAX_ATTEMPTS, set to 5) is reached.
- Handling Unreliable Network Conditions: The implementation handles packet loss by simulating random ACK drops. For testing purposes, the sender skips sending an ACK for every third chunk, forcing the sender to retransmit and ensuring the retransmission mechanism is working correctly. This test feature is commented out in the final submission.
- Use of UDP Sockets: Both the client and server communicate via UDP sockets:
    - Client: The client takes user input (text message), splits it into chunks, and sends them to the server. It continuously listens for ACKs and retransmits any chunk that isn’t acknowledged.
    - Server: The server receives chunks, acknowledges them by sending back ACKs, and reassembles the chunks into the original message. It then prints the message once all chunks are received.
- Timeout and Retransmission Mechanism: The sender manages chunk transmissions with a timeout mechanism using select() to monitor the socket for incoming ACKs. If the select() function indicates no data within the timeout period, the sender checks which chunks still require acknowledgment and retransmits them as necessary. The retry counter ensures that after MAX_ATTEMPTS, the sender aborts the transmission of the problematic chunk.
- Efficient Data Handling: The receiver tracks which chunks have been received using a bitmap (chunks_received array). Once all the chunks are received, the server prints the complete message and resets its internal structures for future transmissions.
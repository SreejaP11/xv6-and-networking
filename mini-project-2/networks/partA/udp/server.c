#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>

#define PORT 8000
#define MAX_LENGTH 1024

char board[3][3];
struct sockaddr_in player1_addr, player2_addr;
socklen_t player1_len, player2_len;

void init_board() {
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            board[i][j] = ' ';
}

int is_valid_move(int row, int col) {
    return row >= 0 && row < 3 && col >= 0 && col < 3 && board[row][col] == ' ';
}

int check_winner(char player) {
    for (int i = 0; i < 3; i++) {
        if (board[i][0] == player && board[i][1] == player && board[i][2] == player)
            return 1;
        if (board[0][i] == player && board[1][i] == player && board[2][i] == player)
            return 1;
    }
    if (board[0][0] == player && board[1][1] == player && board[2][2] == player)
        return 1;
    if (board[0][2] == player && board[1][1] == player && board[2][0] == player)
        return 1;

    return 0;
}

int check_draw(int moves) {
    return moves == 9;
}

void send_board(int sock) {
    char message[MAX_LENGTH];
    snprintf(message, MAX_LENGTH,
             "Current board:\n %c | %c | %c \n---+---+---\n %c | %c | %c \n---+---+---\n %c | %c | %c \n",
             board[0][0], board[0][1], board[0][2],
             board[1][0], board[1][1], board[1][2],
             board[2][0], board[2][1], board[2][2]);

    sendto(sock, message, MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, player1_len);
    sendto(sock, message, MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, player2_len);
}

int create_socket(char const *argv[]) 
{
    int server_fd;
    struct sockaddr_in address;

    if ((server_fd = socket(AF_INET, SOCK_DGRAM, 0)) == 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);
    // Convert and set the server's IP address (passed as argument)
    // if (inet_pton(AF_INET, argv[1], &address.sin_addr) <= 0) {
    //     perror("Invalid address/ Address not supported");
    //     exit(EXIT_FAILURE);
    // }
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }

    return server_fd;
}

int main(int argc, char const *argv[]) 
{
    int server_fd, valread;
    char buffer[MAX_LENGTH] = {0};
    int play = 1;

    player1_len = sizeof(player1_addr);
    player2_len = sizeof(player2_addr);

    // Create the server socket
    server_fd = create_socket(argv);

    printf("Waiting for players to connect...\n");

    // Receive Player 1's information
    recvfrom(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, &player1_len);
    printf("Player 1 connected\n");

    // Receive Player 2's information
    recvfrom(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, &player2_len);
    printf("Player 2 connected\n");

    while (play) {
        // Ask both players if they are ready to play
        int ready1 = 2, ready2 = 2;
        while (ready1 != 1 || ready2 != 1) {
            ready1 = 0;
            ready2 = 0;
            sendto(server_fd, "Are you ready to play? (Yes/No): ", MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, player1_len);
            sendto(server_fd, "Are you ready to play? (Yes/No): ", MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, player2_len);

            // Receive response from Player 1
            valread = recvfrom(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, &player1_len);
            buffer[valread] = '\0'; // Null-terminate the received data
            if (strcmp(buffer, "Yes\n") == 0) {
                ready1 = 1;
            }

            // Receive response from Player 2
            valread = recvfrom(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, &player2_len);
            buffer[valread] = '\0'; // Null-terminate the received data
            if (strcmp(buffer, "Yes\n") == 0) {
                ready2 = 1;
            }
            if (ready1 == 0 && ready2 == 1) {
                sendto(server_fd, "Other player is not yet ready to play\n", MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, player2_len);
            } else if (ready1 == 1 && ready2 == 0) {
                sendto(server_fd, "Other player is not yet ready to play\n", MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, player1_len);
            } else if (ready1 == 0 && ready2 == 0) {
                sendto(server_fd, "Both players are not yet ready to play\n", MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, player1_len);
                sendto(server_fd, "Both players are not yet ready to play\n", MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, player2_len);
            }
        }

        // Initialize board
        init_board();
        send_board(server_fd);
        int player_turn = 1;  // Player 1 starts
        int play_again1, play_again2;
        int game_over = 0;
        int moves = 0;

        // Main game loop
        while (!game_over) {
            int row, col;
            int valid_move = 0;
            struct sockaddr_in *current_player = (player_turn == 1) ? &player1_addr : &player2_addr;
            socklen_t *current_player_len = (player_turn == 1) ? &player1_len : &player2_len;
            char player_symbol = (player_turn == 1) ? 'X' : 'O';
            int bytes_received;
            char play_str[MAX_LENGTH];

            // Receive move and validate
            while (!valid_move) {
                // Notify players
                if (player_turn == 1) {
                    sendto(server_fd, "Your turn (X):\n", MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, player1_len);
                    sendto(server_fd, "Waiting for opponent...\n", MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, player2_len);
                } else {
                    sendto(server_fd, "Your turn (O):\n", MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, player2_len);
                    sendto(server_fd, "Waiting for opponent...\n", MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, player1_len);
                }
                bytes_received = recvfrom(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)current_player, current_player_len);
                buffer[bytes_received] = '\0'; // Null-terminate the received data
                sscanf(buffer, "%d %d", &row, &col);
                row = row - 1;
                col = col - 1;
                if (is_valid_move(row, col)) {
                    valid_move = 1;
                    board[row][col] = player_symbol;
                    moves++;
                } else {
                    sendto(server_fd, "Invalid move, try again\n", MAX_LENGTH, 0, (struct sockaddr *)current_player, *current_player_len);
                    continue;
                }
            }

            // Send updated board to both players
            send_board(server_fd);

            // Check if someone won
            if (check_winner(player_symbol)) {
                game_over = 1;
                snprintf(buffer, MAX_LENGTH, "Player %d (%c) wins!\n", player_turn, player_symbol);
                sendto(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, player1_len);
                sendto(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, player2_len);
            } else if (check_draw(moves)) {
                game_over = 1;
                snprintf(buffer, MAX_LENGTH, "It's a draw!\n");
                sendto(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, player1_len);
                sendto(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, player2_len);
            }

            player_turn = 3 - player_turn;  // Switch turn
            if (game_over == 1) {
                strcpy(buffer, "Would you like to play again?: ");
                sendto(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, player1_len);
                sendto(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, player2_len);
                bytes_received = recvfrom(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, &player1_len);
                buffer[bytes_received] = '\0'; // Null-terminate the received data
                sscanf(buffer, "%s", play_str);
                play_again1 = (strcmp(play_str, "Yes") == 0);

                bytes_received = recvfrom(server_fd, buffer, MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, &player2_len);
                buffer[bytes_received] = '\0'; // Null-terminate the received data
                sscanf(buffer, "%s", play_str);
                play_again2 = (strcmp(play_str, "Yes") == 0);
            }
        }
        if (play_again1 && play_again2) {
            play = 1;
        } else {
            if (play_again1 && !play_again2) {
                sendto(server_fd, "Other player is not interested to play\n", MAX_LENGTH, 0, (struct sockaddr *)&player1_addr, player1_len);
            } else if (!play_again1 && play_again2) {
                sendto(server_fd, "Other player is not interested to play\n", MAX_LENGTH, 0, (struct sockaddr *)&player2_addr, player2_len);
            }
            play = 0;
        }
    }

    close(server_fd);
    return 0;
}

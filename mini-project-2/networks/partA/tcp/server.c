#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>

#define PORT 5000
#define MAX_LENGTH 1024
// char *server_ip = "192.168.1.10";
char board[3][3];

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

void send_board(int socket1, int socket2) {
    char message[MAX_LENGTH];
    snprintf(message, MAX_LENGTH,
             "Current board:\n %c | %c | %c \n---+---+---\n %c | %c | %c \n---+---+---\n %c | %c | %c \n",
             board[0][0], board[0][1], board[0][2],
             board[1][0], board[1][1], board[1][2],
             board[2][0], board[2][1], board[2][2]);

    send(socket1, message, MAX_LENGTH, 0);
    send(socket2, message, MAX_LENGTH, 0);
}

int create_socket(char const *argv[]) 
{
    int server_fd;
    struct sockaddr_in address;
    int opt = 1;

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    address.sin_family = AF_INET;
    // address.sin_addr.s_addr = server_ip;
    address.sin_port = htons(PORT);
    // Convert IP address to binary form and set in the sockaddr_in struct
    if(inet_pton(AF_INET, argv[1], &address.sin_addr) <= 0) {
        perror("Invalid address or Address not supported");
        exit(EXIT_FAILURE);
    }
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, 2) < 0) {  // Listen for 2 clients
        perror("listen");
        exit(EXIT_FAILURE);
    }

    return server_fd;
}

void close_connections(int player1_socket, int player2_socket, int server_fd) {
    close(player1_socket);
    close(player2_socket);
    close(server_fd);
    printf("Connections closed.\n");
    exit(EXIT_SUCCESS);  // Exit the server
}

int main(int argc, char const *argv[]) 
{
    if (argc != 2) {
        printf("Usage: %s <Server IP Address>\n", argv[0]);
        return -1;
    }
    int server_fd, player1_socket, player2_socket, valread;
    int addrlen = sizeof(struct sockaddr_in);
    struct sockaddr_in address;
    char buffer[MAX_LENGTH] = {0};
    int play = 1;
    
    // Create the server socket
    server_fd = create_socket(argv);

    printf("Waiting for players to connect...\n");

    // Accept the first client (Player 1)
    player1_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t *)&addrlen);
    if (player1_socket < 0) {
        perror("accept for Player 1 failed");
        exit(EXIT_FAILURE);
    }
    printf("Player 1 connected\n");

    // Accept the second client (Player 2)
    player2_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t *)&addrlen);
    if (player2_socket < 0) {
        perror("accept for Player 2 failed");
        exit(EXIT_FAILURE);
    }
    printf("Player 2 connected\n");
    while (play) {
        // Ask both players if they are ready to play
        int ready1 = 2, ready2 = 2;
        while(ready1 != 1 || ready2 != 1){
            ready1 = 0;
            ready2 = 0;
            send(player1_socket, "Are you ready to play? (Yes/No): ", MAX_LENGTH, 0);
            send(player2_socket, "Are you ready to play? (Yes/No): ", MAX_LENGTH, 0);

            // Receive response from Player 1
            valread = recv(player1_socket, buffer, MAX_LENGTH, 0);
            buffer[valread] = '\0'; // Null-terminate the received data
            if (strcmp(buffer, "Yes\n") == 0) {
                ready1 = 1;
            }

            // Receive response from Player 2
            valread = recv(player2_socket, buffer, MAX_LENGTH, 0);
            if (valread <= 0) {  // Connection closed or error
                printf("Player 1 disconnected. Closing all connections...\n");
                close_connections(player1_socket, player2_socket, server_fd);
            }
            buffer[valread] = '\0'; // Null-terminate the received data
            if (strcmp(buffer, "Yes\n") == 0) {
                ready2 = 1;
            }
            if(ready1 == 0 && ready2 == 1){
                send(player2_socket, "Other player is not yet ready to play\n", MAX_LENGTH, 0);
            }
            else if(ready1 == 1 && ready2 == 0){
                send(player1_socket, "Other player is not yet ready to play\n", MAX_LENGTH, 0);
            }
            else if(ready1 == 0 && ready2 == 0){
                send(player1_socket, "Both players are not yet ready to play\n", MAX_LENGTH, 0);
                send(player2_socket, "Both players are not yet ready to play\n", MAX_LENGTH, 0);
            }
        }

        // Initialize board
        init_board();
        send_board(player1_socket, player2_socket); 
        int player_turn = 1;  // Player 1 starts
        int play_again1, play_again2;
        int game_over = 0;
        int moves = 0;

        // Main game loop
        while (!game_over) {
            int row, col;
            int valid_move = 0;
            int current_socket = (player_turn == 1) ? player1_socket : player2_socket;
            char player_symbol = (player_turn == 1) ? 'X' : 'O';
            int bytes_received;
            char play_str[MAX_LENGTH];

            // Receive move and validate
            while (!valid_move) {
                // Notify players
                if (player_turn == 1) {
                    send(player1_socket, "Your turn (X):\n", MAX_LENGTH, 0);
                    send(player2_socket, "Waiting for opponent...\n", MAX_LENGTH, 0);
                } else {
                    send(player2_socket, "Your turn (O):\n", MAX_LENGTH, 0);
                    send(player1_socket, "Waiting for opponent...\n", MAX_LENGTH, 0);
                }
                bytes_received = recv(current_socket, buffer, MAX_LENGTH, 0);
                buffer[bytes_received] = '\0'; // Null-terminate the received data
                sscanf(buffer, "%d %d", &row, &col);
                row = row - 1;
                col = col - 1;
                if (is_valid_move(row, col)) {
                    valid_move = 1;
                    board[row][col] = player_symbol;
                    moves++;
                } else {
                    send(current_socket, "Invalid move, try again\n", MAX_LENGTH, 0);
                    continue;
                }
            }

            // Send updated board to both players
            send_board(player1_socket, player2_socket);

            // Check if someone won
            if (check_winner(player_symbol)) {
                game_over = 1;
                snprintf(buffer, MAX_LENGTH, "Player %d (%c) wins!\n", player_turn, player_symbol);
                send(player1_socket, buffer, MAX_LENGTH, 0);
                send(player2_socket, buffer, MAX_LENGTH, 0);
            } else if (check_draw(moves)) {
                game_over = 1;
                snprintf(buffer, MAX_LENGTH, "It's a draw!\n");
                send(player1_socket, buffer, MAX_LENGTH, 0);
                send(player2_socket, buffer, MAX_LENGTH, 0);
            }

            // Switch turn
            player_turn = (player_turn == 1) ? 2 : 1;

            if (game_over == 1) {
                strcpy(buffer, "Would you like to play again?: ");
                send(player1_socket, buffer, MAX_LENGTH, 0);
                send(player2_socket, buffer, MAX_LENGTH, 0);
                bytes_received = recv(player1_socket, buffer, MAX_LENGTH, 0);
                buffer[bytes_received] = '\0'; // Null-terminate the received data
                sscanf(buffer, "%s", play_str);
                play_again1 = (strcmp(play_str, "Yes") == 0);

                bytes_received = recv(player2_socket, buffer, MAX_LENGTH, 0);
                buffer[bytes_received] = '\0'; // Null-terminate the received data
                sscanf(buffer, "%s", play_str);
                play_again2 = (strcmp(play_str, "Yes") == 0);
            }
        }

        if (play_again1 && play_again2) {
            play = 1;
        } else {
            if (play_again1 && !play_again2) {
                send(player1_socket, "Other player is not interested to play\n", MAX_LENGTH, 0);
            } else if (!play_again1 && play_again2) {
                send(player2_socket, "Other player is not interested to play\n", MAX_LENGTH, 0);
            }
            play = 0;
        }
    }
    close_connections(player1_socket, player2_socket, server_fd);
    return 0;
}

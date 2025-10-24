#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>

#define PORT 8000
#define MAX_LENGTH 1024

int create_socket(char const *argv[]) 
{
    int sockfd;
    struct sockaddr_in server_addr;

    // Create socket
    if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    // Set up server address structure
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;
    // Convert and set the server's IP address (passed as argument)
    // if (inet_pton(AF_INET, argv[1], &server_addr.sin_addr) <= 0) {
    //     perror("Invalid address/ Address not supported");
    //     exit(EXIT_FAILURE);
    // }

    return sockfd;
}

void communicate_with_server(int sockfd, struct sockaddr_in *server_addr, socklen_t server_len) {
    char buffer[MAX_LENGTH];
    int valread;
    int play = 1;
    while (1) {
        // Receive server message using recv
        valread = recvfrom(sockfd, buffer, MAX_LENGTH, 0, (struct sockaddr *)server_addr, &server_len);
        
        if (valread <= 0) {
            printf("Connection closed by server. Exiting...\n");
            break; // Exit if server closes connection or an error occurs
        }

        // Null-terminate the received data to avoid printing garbage
        if (valread > 0) {
            buffer[valread] = '\0';
            printf("%s", buffer);
        }
        // If it's the player's turn, take input
        if (strstr(buffer, "Your turn")) {
            printf("Enter your move (row and column): ");
            memset(buffer, 0, MAX_LENGTH);
            fgets(buffer, MAX_LENGTH, stdin);
            sendto(sockfd, buffer, strlen(buffer), 0, (struct sockaddr *)server_addr, server_len);
        }
        else if(strstr(buffer, "Would you like to play")){
            fgets(buffer, MAX_LENGTH, stdin);
            sendto(sockfd, buffer, strlen(buffer), 0, (struct sockaddr *)server_addr, server_len);
            if(strcmp(buffer, "Yes\n") == 0){
                continue;
            }
            else{
                break;
            }
        }
        else if(strstr(buffer, "Other player is not interested") || strstr(buffer, "not yet ready to play.")){
            break;
        }
        else if(strstr(buffer, "Are you ready to play")){
            fgets(buffer, MAX_LENGTH, stdin);
            sendto(sockfd, buffer, strlen(buffer), 0, (struct sockaddr *)server_addr, server_len);
        }
    }
}

int main(int argc, char const *argv[]) 
{
    int sockfd;
    struct sockaddr_in server_addr;
    socklen_t server_len = sizeof(server_addr);

    // Create the UDP socket
    sockfd = create_socket(argv);

    // // Set up server address
    // memset(&server_addr, 0, sizeof(server_addr));
    // server_addr.sin_family = AF_INET;
    // server_addr.sin_port = htons(PORT);
    // server_addr.sin_addr.s_addr = INADDR_ANY;

    // Inform server that the client is ready
    sendto(sockfd, "Client connected", strlen("Client connected"), 0, (struct sockaddr *)&server_addr, server_len);
    communicate_with_server(sockfd, &server_addr, server_len);

    // Close the socket
    close(sockfd);

    return 0;
}

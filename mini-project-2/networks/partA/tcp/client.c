#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <signal.h>

#define PORT 5000
#define MAX_LENGTH 1024
// char *server_ip = "192.168.1.10";

int main(int argc, char const *argv[]) 
{
    if (argc != 2) {
        printf("Usage: %s <Server IP Address>\n", argv[0]);
        return -1;
    }
    int sock = 0, valread;
    struct sockaddr_in serv_addr;
    char buffer[MAX_LENGTH] = {0};
    char message[MAX_LENGTH];

    // Create socket
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        printf("\n Socket creation error \n");
        return -1;
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);

    // Convert IPv4 addresses from text to binary form
    if (inet_pton(AF_INET, argv[1], &serv_addr.sin_addr) <= 0) {
        printf("\nInvalid address / Address not supported \n");
        return -1;
    }

    // Connect to server
    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("\nConnection Failed \n");
        return -1;
    }

    while (1) {
        // Receive server message using recv
        valread = recv(sock, buffer, MAX_LENGTH, 0);
        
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
            fgets(message, MAX_LENGTH, stdin);
            
            // Send message to server
            send(sock, message, MAX_LENGTH, 0);
        }
        else if(strstr(buffer, "Would you like to play")){
            fgets(message, MAX_LENGTH, stdin);
            send(sock, message, MAX_LENGTH, 0);
            if(strcmp(message, "Yes\n") == 0){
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
            fgets(message, MAX_LENGTH, stdin);
            send(sock, message, MAX_LENGTH, 0);
        }
    }

    close(sock);
    return 0;
}

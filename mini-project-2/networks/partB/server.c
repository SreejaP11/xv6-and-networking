#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <time.h>
#include <sys/select.h>

#define PORT 5004
#define CHUNK_SIZE 64
#define MAX_CHUNKS 100
#define MAX_ATTEMPTS 5
#define TIMEOUT 0.1  // seconds

#define PACKET_TYPE_DATA 1
#define PACKET_TYPE_ACK 2

struct packet {
    int packet_type;  // PACKET_TYPE_DATA or PACKET_TYPE_ACK
    int seq_num;
    int total_chunks;  // Only for data packets
    int chunk_size;    // Only for data packets
    char data[CHUNK_SIZE];  // Only for data packets
};

struct incoming_message {
    char *chunks[MAX_CHUNKS];
    int chunks_received[MAX_CHUNKS];
    int total_chunks;
};

struct sockaddr_in client_addr;
socklen_t addr_len = sizeof(client_addr);
struct incoming_message incoming_msg = {0};

void send_message(int sockfd, struct sockaddr_in *peer_addr, socklen_t addr_len, char *message);
void process_received_packet(int sockfd, struct packet *recv_packet, struct sockaddr_in *peer_addr, socklen_t addr_len);

int main() {
    int sockfd;
    struct sockaddr_in server_addr;
    char input_buffer[1024];

    fd_set read_fds;
    struct timeval timeout;

    // Create UDP socket
    if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    // Configure server address
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;  // Accept connections from any IP address
    server_addr.sin_port = htons(PORT);

    // Bind socket to the server address
    if (bind(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    printf("Server is running on port %d\n", PORT);

    while (1) {
        FD_ZERO(&read_fds);
        FD_SET(sockfd, &read_fds);
        FD_SET(STDIN_FILENO, &read_fds);
        int max_fd = sockfd > STDIN_FILENO ? sockfd : STDIN_FILENO;

        timeout.tv_sec = 0;
        timeout.tv_usec = 100000;  // 0.1 seconds

        int activity = select(max_fd + 1, &read_fds, NULL, NULL, &timeout);

        if (activity > 0) {
            if (FD_ISSET(STDIN_FILENO, &read_fds)) {
                fgets(input_buffer, sizeof(input_buffer), stdin);
                input_buffer[strcspn(input_buffer, "\n")] = '\0';
                send_message(sockfd, &client_addr, addr_len, input_buffer);
            }
            if (FD_ISSET(sockfd, &read_fds)) {
                // Data from socket
                struct packet recv_packet;
                int recv_len = recvfrom(sockfd, &recv_packet, sizeof(recv_packet), 0, (struct sockaddr *)&client_addr, &addr_len);
                if (recv_len > 0) {
                    process_received_packet(sockfd, &recv_packet, &client_addr, addr_len);
                }
            }
        }
    }

    close(sockfd);
    return 0;
}

void send_message(int sockfd, struct sockaddr_in *peer_addr, socklen_t addr_len, char *message) {
    int total_chunks = (strlen(message) + CHUNK_SIZE - 1) / CHUNK_SIZE;
    struct packet packet;
    int acks_received[MAX_CHUNKS] = {0};
    time_t timestamps[MAX_CHUNKS];
    int retries[MAX_CHUNKS] = {0};

    fd_set read_fds;
    struct timeval timeout;
    
    // Send all chunks initially
    for (int i = 0; i < total_chunks; i++) {
        int chunk_size = (i == total_chunks - 1) ? strlen(message) - i * CHUNK_SIZE : CHUNK_SIZE;
        strncpy(packet.data, message + i * CHUNK_SIZE, chunk_size);
        packet.data[chunk_size] = '\0';
        packet.packet_type = PACKET_TYPE_DATA;
        packet.seq_num = i;
        packet.total_chunks = total_chunks;
        packet.chunk_size = chunk_size;

        sendto(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)peer_addr, addr_len);
        printf("Sent chunk %d/%d: %s\n", i + 1, total_chunks, packet.data);
        timestamps[i] = time(NULL);
        retries[i] = 1;
    }

    int all_acks_received = 0;
    while (!all_acks_received) {
        // Set up fd_set
        FD_ZERO(&read_fds);
        FD_SET(sockfd, &read_fds);
        // Set timeout
        timeout.tv_sec = 0;
        timeout.tv_usec = 100000;  // 0.1 seconds

        int activity = select(sockfd + 1, &read_fds, NULL, NULL, &timeout);

        if (activity > 0 && FD_ISSET(sockfd, &read_fds)) {
            struct packet recv_packet;
            int recv_len = recvfrom(sockfd, &recv_packet, sizeof(recv_packet), 0, NULL, NULL);
            if (recv_len > 0) {
                if (recv_packet.packet_type == PACKET_TYPE_ACK) {
                    int seq_num = recv_packet.seq_num;
                    acks_received[seq_num] = 1;
                    printf("Received ACK for chunk %d\n", seq_num + 1);
                }
            }
        }

        // Check for retransmissions
        time_t current_time = time(NULL);
        for (int i = 0; i < total_chunks; i++) {
            if (!acks_received[i]) {
                double elapsed = difftime(current_time, timestamps[i]);
                if (elapsed >= TIMEOUT) {
                    if (retries[i] < MAX_ATTEMPTS) {
                        // Resend the chunk
                        int chunk_size = (i == total_chunks - 1) ? strlen(message) - i * CHUNK_SIZE : CHUNK_SIZE;
                        strncpy(packet.data, message + i * CHUNK_SIZE, chunk_size);
                        packet.data[chunk_size] = '\0';
                        packet.packet_type = PACKET_TYPE_DATA;
                        packet.seq_num = i;
                        packet.total_chunks = total_chunks;
                        packet.chunk_size = chunk_size;

                        sendto(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)peer_addr, addr_len);
                        printf("Resent chunk %d/%d: %s\n", i + 1, total_chunks, packet.data);
                        timestamps[i] = current_time;
                        retries[i]++;
                    } else {
                        printf("Failed to send chunk %d after %d attempts. Terminating.\n", i + 1, MAX_ATTEMPTS);
                        return;
                    }
                }
            }
        }

        // Check if all ACKs have been received
        all_acks_received = 1;
        for (int i = 0; i < total_chunks; i++) {
            if (!acks_received[i]) {
                all_acks_received = 0;
                break;
            }
        }
    }

    printf("Message sent to client successfully.\n");
}

void process_received_packet(int sockfd, struct packet *recv_packet, struct sockaddr_in *peer_addr, socklen_t addr_len) {
    if (recv_packet->packet_type == PACKET_TYPE_DATA) {
        int seq_num = recv_packet->seq_num;
        int total_chunks = recv_packet->total_chunks;

        // Initialize incoming_message if necessary
        if (incoming_msg.total_chunks == 0) {
            incoming_msg.total_chunks = total_chunks;
            for (int i = 0; i < total_chunks; i++) {
                incoming_msg.chunks_received[i] = 0;
            }
        }

        if (!incoming_msg.chunks_received[seq_num]) {
            incoming_msg.chunks[seq_num] = malloc(recv_packet->chunk_size + 1);
            memcpy(incoming_msg.chunks[seq_num], recv_packet->data, recv_packet->chunk_size);
            incoming_msg.chunks[seq_num][recv_packet->chunk_size] = '\0';
            incoming_msg.chunks_received[seq_num] = 1;
            printf("Received chunk %d/%d: %s\n", seq_num + 1, total_chunks, incoming_msg.chunks[seq_num]);

            // Skip sending ACK for every third chunk (simulate random loss)
            // if ((seq_num + 1) % 3 != 0) {
                struct packet ack_packet;
                ack_packet.packet_type = PACKET_TYPE_ACK;
                ack_packet.seq_num = seq_num;
                sendto(sockfd, &ack_packet, sizeof(ack_packet), 0, (struct sockaddr *)peer_addr, addr_len);
            // }
        }

        // Check if all chunks received
        int all_chunks_received = 1;
        for (int i = 0; i < incoming_msg.total_chunks; i++) {
            if (!incoming_msg.chunks_received[i]) {
                all_chunks_received = 0;
                break;
            }
        }

        if (all_chunks_received) {
            // Assemble and display message
            printf("\nMessage received from client:\n");
            for (int i = 0; i < incoming_msg.total_chunks; i++) {
                printf("%s", incoming_msg.chunks[i]);
                free(incoming_msg.chunks[i]);  // Free allocated memory
            }
            printf("\n");
            // Reset incoming_msg
            incoming_msg.total_chunks = 0;
        }

    } else if (recv_packet->packet_type == PACKET_TYPE_ACK) {
        // ACKs are handled in send_message function
    }
}

// A File Transfer Client
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/socket.h>

#define PORT 9091
#define BUFFER_SIZE 1024

int main (void) {
    int sockfd;
    char buffer[BUFFER_SIZE];
    char filename[256];
    char received_name[512];

    // Create a Socket
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("Socket Creation Failed");
        return 1;
    }

    // Set the server address
    struct sockaddr_in server_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(PORT),
    };

    if (inet_pton(AF_INET, "127.0.0.1", &server_addr.sin_addr) <= 0) {
        perror("Invalid Address");
        close(sockfd);
        return 1;
    }

    // Connect to the server
    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Connection Failed");
        close(sockfd);
        return 1;
    }
    printf("Connected to server.\n");

    // NEW: keep asking, so you can get many files
    while (1) {
        // Ask User to input a filename
        printf("Enter file name, LIST or QUIT: ");
        if (fgets(filename, sizeof(filename), stdin) == NULL) {
            break;
        }
        filename[strcspn(filename, "\r\n")] = '\0';

        // If the user didn't input a filename
        if (strlen(filename) == 0) {
            printf("No file name entered.\n");
            continue;
        }
        if (strcmp(filename, "QUIT") == 0) {
            break;
        }

        // Send filename to server
        if (send(sockfd, filename, strlen(filename), 0) < 0) {
            perror("Send Failed");
            break;
        }

        // NEW: read the 32-byte header to know the size
        char header[32];
        if (recv(sockfd, header, sizeof(header), MSG_WAITALL) != sizeof(header)) {
            printf("Server disconnected.\n");
            break;
        }
        long size = atol(header);
        if (size < 0) {
            printf("File does not exist on server.\n");
            continue;
        }

        // NEW: LIST goes to the screen, a file goes to disk
        int is_list = strcmp(filename, "LIST") == 0;
        FILE *fp = stdout;

        if (!is_list) {
            printf("File size: %ld bytes\n", size);
            // Make receive name
            snprintf(received_name, sizeof(received_name), "received_%s", filename);
            // Open file to save the received data
            fp = fopen(received_name, "wb");
            if (fp == NULL) {
                perror("File Open Failed");
                break;
            }
        }

        // Receive content from the server, stop when we have "size" bytes
        long total = 0;
        while (total < size) {
            size_t want = BUFFER_SIZE;
            if (size - total < BUFFER_SIZE) want = size - total;

            ssize_t bytes = recv(sockfd, buffer, want, 0);
            if (bytes <= 0) break;

            fwrite(buffer, 1, bytes, fp);
            total += bytes;

            // NEW: progress. \r goes back to the start of the line
            if (!is_list) {
                printf("\rDownloading...... %ld%%", total * 100 / size);
                fflush(stdout);
            }
        }

        if (!is_list) {
            fclose(fp);
            if (total == size)
                printf("\nFile received and saved as: %s\n", received_name);
            else
                printf("\nDownload not complete.\n");
        }
    }

    // Close Socket
    close(sockfd);
    return 0;
}

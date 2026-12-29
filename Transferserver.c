// A File Transfer Server
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <dirent.h>      // NEW: to read a folder
#include <sys/stat.h>    // NEW: to get file size

#define PORT 9091
#define BUFFER_SIZE 1024

int main (void) {
    int server_fd, client_fd;
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);
    char filename[BUFFER_SIZE];

    // Create the Socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("Connect Failed");
        return 1;
    }

    // Allow quick restart of the server
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // Setup the address Family
    struct sockaddr_in server_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(PORT),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };

    // Bind the socket to the port
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        close(server_fd);
        return 1;
    }

    // Listen for client
    if (listen(server_fd, 5) < 0) {
        perror("Listen failed");
        close(server_fd);
        return 1;
    }
    printf("The File Server is listening on Port: %d...\n", PORT);

    //Accept one client
    client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
    if (client_fd < 0) {
        perror("Failed to Accept");
        close(server_fd);
        return 1;
    }

    // NEW: keep serving this client until it disconnects
    while (1) {
        // Receive a Filename
        memset(filename, 0, BUFFER_SIZE);
        ssize_t bytes = recv(client_fd, filename, BUFFER_SIZE - 1, 0);
        if (bytes <= 0) {
            break;
        }
        filename[strcspn(filename, "\r\n")] = '\0';
        printf("Client wants: %s\n", filename);

        // NEW: we send this 32-byte header first, it holds the size
        char header[32] = {0};

        // NEW: folder listing
        if (strcmp(filename, "LIST") == 0) {
            char list[4096] = "";
            DIR *dir = opendir(".");
            struct dirent *entry;
            struct stat info;

            while (dir != NULL && (entry = readdir(dir)) != NULL) {
                // skip folders
                if (stat(entry->d_name, &info) == 0 && S_ISREG(info.st_mode)) {
                    size_t used = strlen(list);
                    snprintf(list + used, sizeof(list) - used, "%s  (%ld bytes)\n",
                             entry->d_name, (long)info.st_size);
                }
            }
            if (dir != NULL) closedir(dir);

            snprintf(header, sizeof(header), "%zu", strlen(list));
            send(client_fd, header, sizeof(header), 0);
            send(client_fd, list, strlen(list), 0);
            continue;
        }

        // Reject empty names and anything that could escape the current dir
        FILE *fp = NULL;
        if (filename[0] != '\0' && strchr(filename, '/') == NULL && strstr(filename, "..") == NULL) {
            // Open the file the client ask for
            fp = fopen(filename, "rb");
        }
        if (fp == NULL) {
            strcpy(header, "-1");   // NEW: -1 means "no such file"
            send(client_fd, header, sizeof(header), 0);
            continue;
        }

        // NEW: get the file size
        fseek(fp, 0, SEEK_END);     // jump to the end
        long size = ftell(fp);      // position at the end = size
        rewind(fp);                 // go back to the start
        snprintf(header, sizeof(header), "%ld", size);
        send(client_fd, header, sizeof(header), 0);
        printf("Sending file: %s\n", filename);

        // Send the file Piece by piece
        char buffer[BUFFER_SIZE];
        size_t bytes_read;
        while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, fp)) > 0) {
            size_t total = 0;
            while (total < bytes_read) {
                ssize_t sent = send(client_fd, buffer + total, bytes_read - total, 0);
                if (sent < 0) {
                    perror("Send Failed");
                    close(client_fd);
                    close(server_fd);
                    return 1;
                }
                total += sent;
            }
        }
        printf("File sent Successfully.\n");
        fclose(fp);
    }

    // Close everything
    close(client_fd);
    close(server_fd);
    return 0;
}

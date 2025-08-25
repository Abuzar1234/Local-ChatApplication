// Add this debug version with more logging to help troubleshoot

#include <stdio.h>
#include <sys/socket.h>
#include <stdlib.h>
#include <unistd.h>
#include <netinet/in.h>
#include <string.h>
#include <pthread.h>
#include <stdbool.h>
#include <errno.h> 

#define MAX_CLIENTS 1000
#define MAX_LENGTH 32
#define MAX_MESSAGE_LENGTH 1024

int client_sockets[MAX_CLIENTS];
unsigned int clients = 0;
pthread_mutex_t mutex;
char clients_username[MAX_CLIENTS][MAX_LENGTH];

// Structure to hold parsed command information
typedef struct {
    bool is_private;
    bool is_Excluded;
    char recipient[MAX_LENGTH];
    char message[MAX_MESSAGE_LENGTH];
} ParsedMessage;

// Function prototypes
bool isEmpty(const char* BUFFER, int bytes_received);
ParsedMessage parseMessage(const char* input);
int findClientByUsername(const char* username);
void sendPrivateMessage(int sender_socket, const char* sender_username, const char* recipient_username, const char* message);
void sendPublicMessage(int sender_socket, const char* sender_username, const char* message);
void sendClientList(int client_socket);
void sendHelpMessage(int client_socket);
void *handle_client(void *arg);

// Check if message is empty (only whitespace, \r, \n)
bool isEmpty(const char* BUFFER, int bytes_received) {
    for (int i = 0; i < bytes_received; i++) {
        if (BUFFER[i] != '\r' && BUFFER[i] != '\n' && BUFFER[i] != ' ') {
            return false;
        }
    }
    return true;
}

// Parse message to determine if it's a command and extract components
ParsedMessage parseMessage(const char* input) {
    ParsedMessage parsed = {false, false, "", ""};
    
    // Check for private message format: @username message
    if (input[0] == '@') {
        parsed.is_private = true;
        
        // Find the space after username
        const char* space = strchr(input + 1, ' ');
        if (space != NULL) {
            // Extract recipient username
            int username_len = space - (input + 1);
            if (username_len < MAX_LENGTH) {
                strncpy(parsed.recipient, input + 1, username_len);
                parsed.recipient[username_len] = '\0';
                
                // Extract message (skip the space)
                strncpy(parsed.message, space + 1, MAX_MESSAGE_LENGTH - 1);
                parsed.message[MAX_MESSAGE_LENGTH - 1] = '\0';
            } else {
                // Username too long, treat as regular message
                parsed.is_private = false;
                strncpy(parsed.message, input, MAX_MESSAGE_LENGTH - 1);
                parsed.message[MAX_MESSAGE_LENGTH - 1] = '\0';
            }
        } else {
            // No space found after @username, treat as regular message
            parsed.is_private = false;
            strncpy(parsed.message, input, MAX_MESSAGE_LENGTH - 1);
            parsed.message[MAX_MESSAGE_LENGTH - 1] = '\0';
        }
    } else {
        // Regular public message
        strncpy(parsed.message, input, MAX_MESSAGE_LENGTH - 1);
        parsed.message[MAX_MESSAGE_LENGTH - 1] = '\0';
    }

    //excluding the username
    if(input[0] == '!'){
        parsed.is_Excluded = true;
    }

    const char* space = strchr(input + 1, ' ');
    if(space != NULL){
        size_t username_len = space - (input + 1);
        if(username_len < MAX_LENGTH){
            strncpy(parsed.recipient, input + 1, username_len);
            parsed.recipient[username_len] = '\0';

            strncpy(parsed.message, space + 1, MAX_MESSAGE_LENGTH - 1);
            parsed.message[MAX_MESSAGE_LENGTH - 1] = '\0';
        }
        else{
            parsed.is_private = false;
            parsed.is_Excluded = false;
            strncpy(parsed.message, input, MAX_MESSAGE_LENGTH - 1);
            parsed.message[MAX_MESSAGE_LENGTH - 1] = '\0';
        }        
    }else{
        strncpy(parsed.message, input, MAX_MESSAGE_LENGTH - 1);
        parsed.message[MAX_MESSAGE_LENGTH - 1] = '\0';
    }
    
    return parsed;
}

// Find client socket by username (must be called with mutex locked)
int findClientByUsername(const char* username) {
    for (int i = 0; i < clients; i++) {
        if (strcmp(clients_username[i], username) == 0) {
            return client_sockets[i];
        }
    }
    return -1; // Not found
}


// Send private message to specific user
void sendPrivateMessage(int sender_socket, const char* sender_username, const char* recipient_username, const char* message) {
    char formatted_message[2048];
    char confirmation[1024];
    
    pthread_mutex_lock(&mutex);
    
    int recipient_socket = findClientByUsername(recipient_username);
    
    if (recipient_socket == -1) {
        // Recipient not found
        snprintf(confirmation, sizeof(confirmation), 
                "[SYSTEM] User '%s' not found or offline.\n", recipient_username);
        send(sender_socket, confirmation, strlen(confirmation), 0);
    } else if (recipient_socket == sender_socket) {
        // User trying to message themselves
        snprintf(confirmation, sizeof(confirmation), 
                "[SYSTEM] You cannot send a private message to yourself.\n");
        send(sender_socket, confirmation, strlen(confirmation), 0);
    } else {
        // Send private message to recipient
        snprintf(formatted_message, sizeof(formatted_message), 
                "[PRIVATE from %s]: %s\n", sender_username, message);
        
        if (send(recipient_socket, formatted_message, strlen(formatted_message), 0) >= 0) {
            // Send confirmation to sender
            snprintf(confirmation, sizeof(confirmation), 
                    "[SYSTEM] Private message sent to %s: %s\n", recipient_username, message);
            send(sender_socket, confirmation, strlen(confirmation), 0);
        } else {
            // Failed to send
            snprintf(confirmation, sizeof(confirmation), 
                    "[SYSTEM] Failed to send message to %s.\n", recipient_username);
            send(sender_socket, confirmation, strlen(confirmation), 0);
        }
    }
    pthread_mutex_unlock(&mutex);
}

// Send public message to all clients except sender
void sendPublicMessage(int sender_socket, const char* sender_username, const char* message) {
    char formatted_message[2048];
    
    snprintf(formatted_message, sizeof(formatted_message), "%s: %s\n", sender_username, message);
    
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < clients; i++) {
        if (client_sockets[i] != sender_socket && client_sockets[i] != 0) {
            if (send(client_sockets[i], formatted_message, strlen(formatted_message), 0) < 0) {
                perror("Send failed");
            }
        }
    }
    pthread_mutex_unlock(&mutex);
}

void sendExcludedMessage(int sender_socket, const char* sender_username, const char* recipient_username, const char* message){
    char formatted_message[2048];
    char confirmation[1024];

    int recipient_socket = findClientByUsername(recipient_username);

    //what if he/she or went offline in meant time
    if(recipient_socket == -1){
        snprintf(confirmation, sizeof(confirmation), "[SYSTEM] User %s is offline or does not exist\n", recipient_username);
        send(sender_socket,confirmation, strlen(confirmation), 0);
    }
    else if(sender_socket == recipient_socket){
        snprintf(confirmation, sizeof(confirmation), "[SYSTEM] You cannot exclude yourself");
        send(sender_socket, confirmation, strlen(confirmation), 0);
    }

    else{
        snprintf(formatted_message, sizeof(formatted_message), "%s [Excluded %s from message]: %s\n", sender_username, 
                recipient_username, message);

        pthread_mutex_lock(&mutex);

        //Used loop to send the message wihout excluded client
        for(int i = 0; i < clients; i++)
        {
            if(client_sockets[i] != recipient_socket && client_sockets[i] != sender_socket){
                send(client_sockets[i], formatted_message, strlen(formatted_message), 0);
            }
        }
        pthread_mutex_unlock(&mutex);
    }
}
// Send list of online users to client
void sendClientList(int client_socket) {
    char user_list[4096] = "[SYSTEM] Online users: ";
    char temp[MAX_LENGTH + 2];
    bool first = true;
    
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < clients; i++) {
        if (client_sockets[i] != 0) {
            if (!first) {
                strcat(user_list, ", ");
            }
            snprintf(temp, sizeof(temp), "%s", clients_username[i]);
            strcat(user_list, temp);
            first = false;
        }
    }
    pthread_mutex_unlock(&mutex);
    
    strcat(user_list, "\n");
    send(client_socket, user_list, strlen(user_list), 0);
}

// Send help message to client
void sendHelpMessage(int client_socket) {
    const char* help_text = 
        "[SYSTEM] Chat Commands:\n"
        "  @username message - Send private message to username\n"
        "  /users - List all online users\n"
        "  /help - Show this help message\n"
        "  Regular messages are sent to all users\n";
        "  !username message - send messages except username\n";
    
    send(client_socket, help_text, strlen(help_text), 0);
}

void *handle_client(void *arg) {
    int client_socket = *(int *)arg;
    free(arg);
    printf("Client connected with id: %d\n", client_socket);
    fflush(stdout);

    char BUFFER[1024];
    int bytes_received;

    // Send username prompt
    const char* prompt = "Enter username: ";
    if (send(client_socket, prompt, strlen(prompt), 0) < 0) {
        printf("ERROR: Failed to send username prompt to client %d: %s\n", client_socket, strerror(errno));
        close(client_socket);
        return NULL;
    }

    // Receive username
    bytes_received = recv(client_socket, BUFFER, sizeof(BUFFER) - 1, 0);
    if (bytes_received <= 0) {
        printf("Failed to receive username from Client(%d): %s\n", client_socket, strerror(errno));
        fflush(stdout);
        close(client_socket);
        return NULL;
    }
    BUFFER[bytes_received] = '\0';

    // Clean username (remove \r and \n)
    int len = strlen(BUFFER);
    while (len > 0 && (BUFFER[len - 1] == '\r' || BUFFER[len - 1] == '\n')) {
        BUFFER[len - 1] = '\0';
        len--;
    }

    // Handle empty username and enforce length limit
    if (len == 0 || isEmpty(BUFFER, len)) {
        strcpy(BUFFER, "Anonymous");
        len = strlen(BUFFER);
    }
    if (len >= MAX_LENGTH) {
        BUFFER[MAX_LENGTH - 1] = '\0';
        len = MAX_LENGTH - 1;
    }

    // Store username in global array
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < clients; i++) {
        if (client_sockets[i] == client_socket) {
            strncpy(clients_username[i], BUFFER, MAX_LENGTH - 1);
            clients_username[i][MAX_LENGTH - 1] = '\0';
            break;
        }
    }
    pthread_mutex_unlock(&mutex);
    
    printf("Client(%d) username: %s\n", client_socket, BUFFER);
    fflush(stdout);
    
    // Send welcome message and help
    char welcome_msg[1200];
    snprintf(welcome_msg, sizeof(welcome_msg), 
            "[SYSTEM] Welcome %s! Type /help for commands.\n", BUFFER);
    send(client_socket, welcome_msg, strlen(welcome_msg), 0);

    // Main message loop
    while ((bytes_received = recv(client_socket, BUFFER, sizeof(BUFFER) - 1, 0)) > 0) {
        BUFFER[bytes_received] = '\0';
        
        if (isEmpty(BUFFER, bytes_received)) {
            printf("Client(%d) sent: [empty]\n", client_socket);
            fflush(stdout);
            continue;
        }
        
        // Clean message
        len = strlen(BUFFER);
        while (len > 0 && (BUFFER[len - 1] == '\r' || BUFFER[len - 1] == '\n')) {
            BUFFER[len - 1] = '\0';
            len--;
        }
        
        printf("Client(%d) sent: %s\n", client_socket, BUFFER);
        fflush(stdout);
        
        // Find sender's username
        pthread_mutex_lock(&mutex);
        char* sender_username = NULL;
        for (int i = 0; i < clients; i++) {
            if (client_sockets[i] == client_socket) {
                sender_username = clients_username[i];
                break;
            }
        }
        pthread_mutex_unlock(&mutex);
        
        if (sender_username == NULL) {
            sender_username = "Unknown";
        }
        
        // Handle special commands
        if (strcmp(BUFFER, "/help") == 0) {
            sendHelpMessage(client_socket);
        } else if (strcmp(BUFFER, "/users") == 0) {
            sendClientList(client_socket);
        } else {
            // Parse the message
            ParsedMessage parsed = parseMessage(BUFFER);
            
            if (parsed.is_private) {
                // Send private message
                sendPrivateMessage(client_socket, sender_username, parsed.recipient, parsed.message);
            } else if(parsed.is_Excluded){
                sendExcludedMessage(client_socket, sender_username, parsed.recipient, parsed.message);
            }
            else {
                // Send public message
                sendPublicMessage(client_socket, sender_username, parsed.message);
            }
        }
    }

    // Handle client disconnection
    if (bytes_received == 0) {
        printf("Client disconnected with id (%d)\n", client_socket);
        fflush(stdout);
    } else if (bytes_received == -1) {
        printf("Recv failed for client (%d): %s\n", client_socket, strerror(errno));
    }

    // Client cleanup
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < clients; i++) {
        if (client_sockets[i] == client_socket) {
            printf("Removing client %s from slot %d\n", clients_username[i], i);
            fflush(stdout);
            
            // Move the last client to this position to avoid gaps
            if (i != clients - 1) {
                client_sockets[i] = client_sockets[clients - 1];
                strcpy(clients_username[i], clients_username[clients - 1]);
            }
            
            // Clear the last position
            client_sockets[clients - 1] = 0;
            memset(clients_username[clients - 1], 0, MAX_LENGTH);
            clients--;
            break;
        }
    }
    pthread_mutex_unlock(&mutex);

    close(client_socket);
    return NULL;
}

int main() {
    printf("DEBUG: Starting chat server...\n");
    
    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        printf("ERROR: Failed to create socket: %s\n", strerror(errno));
        return 1;
    }
    printf("DEBUG: Socket created successfully (fd: %d)\n", socket_fd);

    // Allow port reuse to prevent "Address already in use" errors
    int opt = 1;
    if (setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        printf("ERROR: setsockopt SO_REUSEADDR failed: %s\n", strerror(errno));
        close(socket_fd);
        return 1;
    }
    printf("DEBUG: SO_REUSEADDR set successfully\n");
    
    // Try to set SO_REUSEPORT if available
    #ifdef SO_REUSEPORT
    if (setsockopt(socket_fd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt)) < 0) {
        printf("WARNING: setsockopt SO_REUSEPORT failed: %s (not critical)\n", strerror(errno));
    } else {
        printf("DEBUG: SO_REUSEPORT set successfully\n");
    }
    #else
    printf("INFO: SO_REUSEPORT not available on this system\n");
    #endif

    struct sockaddr_in serverDescription;
    serverDescription.sin_addr.s_addr = INADDR_ANY;
    serverDescription.sin_family = AF_INET;
    serverDescription.sin_port = htons(8090);

    printf("DEBUG: Attempting to bind to port 8090...\n");
    if (bind(socket_fd, (struct sockaddr *)&serverDescription, sizeof(serverDescription)) < 0) {
        printf("ERROR: Failed to bind to port 8090: %s\n", strerror(errno));
        printf("TIP: Port might be in use. Try: sudo lsof -i :8090\n");
        close(socket_fd);
        return 1;
    }
    printf("SUCCESS: Bind successful to port 8090\n");

    if (listen(socket_fd, MAX_CLIENTS) < 0) {
        printf("ERROR: Failed to listen: %s\n", strerror(errno));
        close(socket_fd);
        return 1;
    }
    printf("SUCCESS: Server listening on port 8090...\n");
    printf("INFO: You can now connect using: telnet localhost 8090\n");
    printf("INFO: Private message format: @username message\n");
    printf("INFO: Commands: /help, /users\n");

    pthread_mutex_init(&mutex, NULL);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_sockets[i] = 0;
        memset(clients_username[i], 0, MAX_LENGTH); 
    }

    printf("DEBUG: Waiting for connections...\n");
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        
        printf("DEBUG: Calling accept()...\n");
        int client_socket = accept(socket_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_socket < 0) {
            printf("ERROR: Accept failed: %s\n", strerror(errno));
            continue;
        }
        
        printf("DEBUG: New connection accepted (socket: %d)\n", client_socket);
        
        pthread_mutex_lock(&mutex);
        if (clients < MAX_CLIENTS) {
            client_sockets[clients] = client_socket;
            clients++;
            printf("SUCCESS: Client added. Total clients: %d\n", clients);
            fflush(stdout);
        } else {
            printf("WARNING: Max clients reached (%d/%d)\n", clients, MAX_CLIENTS);
            const char* max_msg = "[SYSTEM] Server full. Try again later.\n";
            send(client_socket, max_msg, strlen(max_msg), 0);
            close(client_socket);
            pthread_mutex_unlock(&mutex);
            continue;
        }
        pthread_mutex_unlock(&mutex);
        
        pthread_t thread;
        int *socket_thread = malloc(sizeof(int));
        *socket_thread = client_socket;
        if (pthread_create(&thread, NULL, handle_client, socket_thread) != 0) {
            printf("ERROR: Thread creation failed: %s\n", strerror(errno));
            close(client_socket);
            pthread_mutex_lock(&mutex);
            clients--;
            pthread_mutex_unlock(&mutex);
            free(socket_thread);
            continue;
        }
        pthread_detach(thread);
        printf("DEBUG: Thread created for client %d\n", client_socket);
    }

    pthread_mutex_destroy(&mutex);
    printf("Closing listening socket...\n");
    close(socket_fd);
    return 0;
}
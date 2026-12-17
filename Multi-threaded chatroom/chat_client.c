#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/ioctl.h>  
#include <signal.h>
#include <errno.h>
#include <sys/time.h>
#include "udp.h"  

// everything both threads need, bundled together
struct client_info{
    int sd;                             // the socket
    struct sockaddr_in server_addr;     // where the server is
    FILE* chat_file;                    // chat log
    int rows;                           // terminal height, needed by both threads
    pthread_mutex_t screen_lock;        // only one thread draws on the screen at a time
};

// the signal handler can't be given arguments, so it reaches main's info through this
static struct client_info *g_info = NULL; 

// set to 1 once disconn$ has been sent (by the sender or the Ctrl + C handler)
static volatile sig_atomic_t g_leaving = 0;

// sender thread: reads line from the keyboard and sends them
void *sender(void *arg){
    struct client_info *info = (struct client_info *)arg;   //(struct client_info *) is a cast; tells the compiler
                                                            //this pointer really points to a struct client_info
    char client_request[BUFFER_SIZE];   // this thread's own buffer
    int rc;

    while(1) {
        // 1. read a line; stop if input has ended
        if (fgets(client_request, BUFFER_SIZE, stdin) == NULL){
            g_leaving = 1;
            rc = udp_socket_write(info->sd, &info->server_addr, "disconn$", strlen("disconn$") + 1);
            if (rc < 0){
                perror("send");
            }
            break;
        }
        pthread_mutex_lock(&info->screen_lock);
        printf("\033[%d;1H", info->rows);
        printf("\033[2K");
        printf("> ");
        fflush(stdout);
        pthread_mutex_unlock(&info->screen_lock);

        // 2. remove the trailing '\n'
        client_request[strcspn(client_request, "\n")] = '\0';
        
        // 3. skip empty lines
        if (strlen(client_request) == 0){
            continue;
        }
        // 4. send it to the server
        rc = udp_socket_write(info->sd, &info->server_addr, client_request, strlen(client_request) + 1); // info is a pointer to main's struct, so use ->
        if (rc < 0) {                   //socket functions return -1 on failure
            perror("send");
        }
        // 5. stop on disconn$
        if (strcmp(client_request, "disconn$") == 0){
            g_leaving = 1;
            break;
        }
    }
    return NULL; // sender returns a void *
}

void display(struct client_info *info, const char *line){
    pthread_mutex_lock(&info->screen_lock);
    printf("\0337");        // save cursor (where the user is typing)
    printf("\033[%d;1H", info->rows -1);
    printf("\n%s", line);
    printf("\0338");        // restore cursor
    printf("\033[%dd", info->rows); // VS Code workaround 
    fflush(stdout);
    pthread_mutex_unlock(&info->screen_lock);   // only the listener writes the log, so no lock needed

    fprintf(info->chat_file, "%s\n", line);     // log
    fflush(info->chat_file);
}

void *listener(void *arg){
    struct client_info *info = (struct client_info *)arg;
    char server_response[BUFFER_SIZE];  // this thread's own buffer
    char line[BUFFER_SIZE];             // room to build "[error] ... " etc 
    char current_room [64] = "lobby";
    struct sockaddr_in responder_addr;
    int rc;

    while(1){
        rc = udp_socket_read(info->sd, &responder_addr, server_response, BUFFER_SIZE - 1);
        if (rc < 0) {
            if (errno == EINTR){        // interrupted by Ctrl+C's signal: just read again
                continue;
            } else if (errno == EAGAIN || errno == EWOULDBLOCK){
                if (g_leaving == 1){
                    display(info, "No reply from server. Exiting.");
                    break;
                }
                continue;   // not leaving, just quiet, keep waiting
            }
            perror("recv");
            continue;
        }
        server_response[rc] = '\0';        
        server_response[strcspn(server_response, "\n")] = '\0';

        if (strcmp(server_response, "ping$") == 0){     // return ping$ automatically
            udp_socket_write(info->sd, &info->server_addr, "ret-ping$", strlen("ret-ping$") + 1);
            continue;
        }
        // split the "type$ text" at the first $
        char *dollar = strchr(server_response, '$');    // look for '$' in server_response
        if (dollar == NULL){                            // message does not follow protocol
            display(info, server_response);             // no prefix: show it anyway
            continue;
        }
        *dollar = '\0';                     // replace '$' with '\0', so server_response now reads as just the type. 
        char *text = dollar + 1;            // text starts right after the '$'
        if (*text == ' '){
            text ++;                        // skip one space
        }
        char *type = server_response;

        if (strcmp(type, "msg") == 0){  
            snprintf(line, sizeof line, "[%s] %s", current_room, text); 
            display(info, line);
        } else if (strcmp(type, "err") == 0){
            snprintf(line, sizeof line, "[error] %s", text);
            display(info, line);
            if (g_leaving == 1){
                break;
            }
        } else if ((strcmp(type, "bye") == 0) || (strcmp(type, "kicked") == 0)){
            display(info, text);
            break; 
        } else if (strcmp(type, "room") == 0){
            snprintf(current_room, sizeof current_room, "%s", text);
        } else if (strcmp(type, "received_dm") == 0){
            snprintf(line, sizeof line, "<Private> from %s", text);
            display(info, line);
        } else if (strcmp(type, "sent_dm") == 0){
            snprintf(line, sizeof line, "<Private> to %s", text);
            display(info, line);
        } else if (strcmp(type, "muted") == 0){
            snprintf(line, sizeof line, "You muted %s.", text);
            display(info, line);
        } else if (strcmp(type, "unmuted") == 0){
            snprintf(line, sizeof line, "You unmuted %s.", text);
            display(info, line);
        } else {
            snprintf(line, sizeof line, "%s$ %s", type, text);
            display(info, line);            
        }
    }
    return NULL;    
}

void restore_screen(int rows){
    printf("\033[r");
    printf("\033[%d;1H", rows);
    printf("\033[2K");
    fflush(stdout);
}

// runs when the user presses ctrl + c: ask to leave, so the normal exit path restores the screen
static void on_sigint(int sig){
    (void)sig;      // unused parameter: silences the warning
    if (g_info != NULL){
        g_leaving = 1;
        udp_socket_write(g_info->sd, &g_info->server_addr, "disconn$", strlen("disconn$") + 1);
    }
}

// client code
int main(int argc, char* argv[]) {

    // ./chat_client 6666 -> argc == 2, argv[1] = "6666"
    int port = (argc > 1) ? atoi (argv[1]) : 0; // atoi turns "6666" into 6666

    struct client_info info;        // the shared struct

    // This function opens a UDP socket,
    // binding it to all IP interfaces of this machine,
    // and port from the argument, or 0 for any free port
    // (See details of the function in udp.h)
    info.sd = udp_socket_open(port);

    struct sockaddr_in my_addr;     // will be filled in with our own address
    socklen_t len = sizeof my_addr; // tells getsockname how big my_addr is
    if (getsockname(info.sd, (struct sockaddr *)&my_addr, &len) < 0){
        perror("getsockname");
        close(info.sd);
        return 1;
    }
    int my_port = ntohs(my_addr.sin_port);

    if (port != 0 && my_port != port){
        fprintf(stderr, "Could not use port %d (it is likely already in use)\n", port);
        close(info.sd);
        return 1;
    }

    char filename[64];
    snprintf(filename, sizeof filename, "iChat_%d.txt", my_port);
    info.chat_file = fopen(filename, "a");
    if (info.chat_file == NULL){
        perror("fopen");
        close(info.sd);
        return 1;
    }

    if (set_socket_addr(&info.server_addr, "127.0.0.1", SERVER_PORT) < 0){
        printf("invalid server address\n");
        fclose(info.chat_file);
        close(info.sd);
        return 1;
    }

    // find terminal height
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_row > 2){
        info.rows = ws.ws_row;
    } else {
        info.rows = 24;     // not a real terminal: assume normal size
    }

    // set up the split screen
    printf("\033[2J");                      // clear the screen
    printf("\033[H");                       // move cursor to top left
    printf("Chat log: %s", filename);
    printf("\033[1;%dr", info.rows - 1);    // set scroll region, rows 1 to rows -1
    printf("\033[%d;1H", info.rows);        // move cursor to row 'rows', column 1
    printf("> ");
    fflush(stdout);

    pthread_mutex_init(&info.screen_lock, NULL);

    g_info = &info;     // let the handler find our socket and server address

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);      // start with all settings zeroed
    sa.sa_handler = on_sigint;
    sigemptyset(&sa.sa_mask);       // don't block other signals while it runs
    sa.sa_flags = SA_RESTART;       
    sigaction(SIGINT, &sa, NULL);

    struct timeval tv;
    tv.tv_sec = 2;
    tv.tv_usec = 0;
    // setsockopt changes a setting on a socket, the setting here is "receive timeout". &tv passes the duration
    setsockopt(info.sd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); // reads give up after 2s with no packet

    pthread_t sender_thread;
    if (pthread_create(&sender_thread, NULL, sender, &info) != 0){
        restore_screen(info.rows);
        printf("could not create sender thread\n");
        fclose(info.chat_file);
        close(info.sd);
        return 1;
    }
    pthread_t listener_thread;
    if (pthread_create(&listener_thread, NULL, listener, &info) != 0){
        restore_screen(info.rows);
        printf("could not create listener thread\n");
        fclose(info.chat_file);
        close(info.sd);
        return 1;
    }

    pthread_join(listener_thread, NULL);    // only the listener decides when we exit; returning from main ends the sender

    pthread_mutex_destroy(&info.screen_lock);

    fclose(info.chat_file);
    close(info.sd);

    restore_screen(info.rows);

    return 0;
}
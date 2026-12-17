#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>

#include "rooms.h"
#include "handlers.h"

#define PING 1
#define REMOVE 2

#define QUEUE_SIZE 256
#define NUM_WORKERS 16


// struct for params
typedef struct {
    char text[BUFFER_SIZE];
    struct sockaddr_in addr;
    int sd;
} request;


static request* queue[QUEUE_SIZE]; // queue for client requests
static int q_head = 0;  // next slot to pop
static int q_tail = 0;  // next slot to push

static sem_t empty_slots;  // counts free slots   (starts at QUEUE_SIZE), listener waits on it
static sem_t full_slots;   // counts queued items (starts at 0), workers wait on it
static pthread_mutex_t q_lock = PTHREAD_MUTEX_INITIALIZER;  // protects q_head / q_tail



// error messages
static const char* error_msgs[] = {
    [OK] = "",
    [ERR_NAME_TOO_LONG] = "Name is too long (max 31 characters)",
    [ERR_NAME_TAKEN] = "That name is already taken",
    [ERR_ALREADY_CONNECTED] = "You are already connected",
    [ERR_NO_MEMORY] = "Server error: out of memory",
    [ERR_NAME_NOT_FOUND] = "No user with that name",
    [ERR_NOT_CONNECTED] = "You are not connected. Use conn$ <name>",
    [ERR_RECIPIENT_NOT_FOUND] = "Recipient not found",
    [ERR_NOT_MUTED] = "User is not muted",
    [ERR_ALREADY_MUTED] = "User is already muted",
    [ERR_EMPTY_NAME] = "Name cannot be empty",
    [ERR_TARGET_NOT_FOUND] = "Target user not found",
    [ERR_INVALID_REQUEST] = "Invalid request",
    [ERR_SAME_NAME] = "That is already your name",
    [ERR_EMPTY_MSG] = "Message cannot be empty",
    [ERR_NOT_ADMIN] = "Only the admin can kick clients",
    [ERR_MUTE_LIST_FULL] = "Your mute list is full",
    [ERR_SELF] = "You cannot do that to yourself",
    [ERR_MAX_ROOMS_REACHED] = "Room capacity reached, no new room can be added",
    [ERR_EMPTY_ROOM_NAME] = "Room name cannot be empty",
    [ERR_SAME_ROOM] = "You are already in this room",
    [ERR_LEAVING_LOBBY] = "Can't leave the lobby. Use disconn$ to disconnect",
    [ERR_ROOM_NAME_TOO_LONG] = "Room name is too long(max 31 characters) ",

};

static const char* error_message(handler_result_t res) {
    
    if (res < 0 || res >= sizeof error_msgs / sizeof error_msgs[0] ||
        error_msgs[res] == NULL)
        return "Unknown error";

    return error_msgs[res];

}

static void queue_push(request* req) {
    // wait for empty slot to be available
    sem_wait(&empty_slots);

    // lock
    pthread_mutex_lock(&q_lock);

    // enqueue request
    queue[q_tail] = req;
    q_tail = (q_tail + 1) % QUEUE_SIZE;

    // unlock
    pthread_mutex_unlock(&q_lock);

    // post to full slots
    sem_post(&full_slots);

}

static request* queue_pop(void) {
    // wait for slots to be filled
    sem_wait(&full_slots);

    // lock
    pthread_mutex_lock(&q_lock);

    // dequeue request
    request *r = queue[q_head];
    q_head = (q_head + 1) % QUEUE_SIZE;

    // unlock
    pthread_mutex_unlock(&q_lock);

    // post to empty slots
    sem_post(&empty_slots);

    return r;
}

static void* worker_thread(void* arg) {
    (void)arg; // no arguments used

    // workers run for the lifetime of the server
    while (1) {
        // worker thread waits on requests from the queue
        request* req = queue_pop();

        handler_result_t result =
            handle_request(req->text, &req->addr, req->sd);

        if (result != OK) {
            char out[BUFFER_SIZE];
            snprintf(out, BUFFER_SIZE, "err$ %s", error_message(result));
            // send error message to client
            udp_socket_write(req->sd, &req->addr, out, strlen(out) + 1);
        }
        free(req);
    }


    return NULL;
}





static void* listen_thread(void *arg) {
    int sd = *(int*)arg;

    while (1) {
        // Storage for request and response messages
        char client_request[BUFFER_SIZE];

        // Variable to store incoming client's IP address and port
        struct sockaddr_in client_address;

        // This function reads incoming client request from
        // the socket at sd.
        // (See details of the function in udp.h)

        /*
        rc > 0: bytes received
        rc == 0: empty packet
        rc < 0: error
        */
        
        int rc =  udp_socket_read(sd, &client_address, client_request, BUFFER_SIZE - 1);


        // Successfully received an incoming request
        if (rc > 0) {
            // ensure request is properly terminated
            client_request[rc] = '\0';


            // handle client request
            request *req = malloc(sizeof *req);
            // check if malloc succeeds
            if (req == NULL) {
                perror("malloc");
                continue;
            }

            
            // initialise req params
            strcpy(req->text, client_request);
            req->addr = client_address;
            req->sd = sd;

            queue_push(req);
    
           
        }
    }

    return NULL;
    
}

static void* sweep_thread(void *arg) {
    int sd = *(int *)arg;
    while(1) {
        // check every second
        sleep(1);
        // check least recently active client
        int action = 0;
        struct sockaddr_in address;

        pthread_mutex_lock(&heap_lock);
        client_node* node = heap_peek();
        time_t now = time(NULL);
        if (node != NULL &&
            now - node->last_active> INACTIVITY_LIMIT) {
            address = node->address;
            if (node->pinged) {
                // if already pinged, remove if timeout exceeded
                if (now - node->last_active >
                    PING_TIMEOUT + INACTIVITY_LIMIT) {
                    action = REMOVE;
                    }
                
            } else {
                action = PING;
                node->pinged = 1;
            }
        }
        pthread_mutex_unlock(&heap_lock);

        if (action == REMOVE) {
            // if already pinged, removee
            inactive_remove(&address, sd);
        }
        if (action == PING) {
            // if not pinged, ping and set flag
            char msg[] = "ping$";
            udp_socket_write(sd, &address, msg,
                                strlen(msg) + 1);
        }

    }
    return NULL;
    
}


int main(void) {
    // This function opens a UDP socket,
    // binding it to all IP interfaces of this machine,
    // and port number SERVER_PORT
    // (See details of the function in udp.h)
    
   
    // init semaphores
    sem_init(&empty_slots, 0, QUEUE_SIZE);
    sem_init(&full_slots, 0, 0);

    int sd = udp_socket_open(SERVER_PORT);
    assert(sd > -1);

    // create worker threads at start
    for (int i = 0; i < NUM_WORKERS; i++) {
        pthread_t worker;
        pthread_create(&worker, NULL, worker_thread, NULL);
    }

    // init chatrooms
    rooms_init();
    // create listener and sweeper threads
    pthread_t listener, sweeper;
    pthread_create(&listener, NULL, listen_thread, &sd);
    pthread_create(&sweeper, NULL, sweep_thread, &sd);

    pthread_join(listener, NULL);


    return 0;
}

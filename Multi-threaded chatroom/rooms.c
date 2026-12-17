#include "rooms.h"


room rooms[MAX_ROOMS]; 

int num_rooms = 1;
static pthread_mutex_t history_lock = PTHREAD_MUTEX_INITIALIZER; 

room* lobby(void) {
    return &rooms[0];
}

room* find_room(const char* name) {
    for (int i = 0; i < num_rooms; i++) {
        if (strcmp(rooms[i].name, name) == 0) {
            return &rooms[i];
        }
    }
    return NULL;
}

room* find_or_create_room(const char* name) {
    room *tmp = find_room(name);

    // room exists, return it 
    if (tmp != NULL) return tmp;
    
    // max number of rooms reached
    if (num_rooms == MAX_ROOMS) {
        return NULL;
    }

    // initialise room
    strcpy(rooms[num_rooms].name, name);
    return &rooms[num_rooms++];
}


void rooms_init(void) {
    strcpy(rooms[0].name, LOBBY_NAME);  // slot 0 is always the lobby
}

void room_add_history(room* r, const char* msg) {
    pthread_mutex_lock(&history_lock);

    // copy message to circular history buffer
    strcpy(r->history[r->history_next], msg);
    r->history_next = (r->history_next + 1) % HISTORY_SIZE;
    if (r->history_count < HISTORY_SIZE) r->history_count++;

    pthread_mutex_unlock(&history_lock);
}


void room_send_history(room* r, struct sockaddr_in* addr, int sd) {
    pthread_mutex_lock(&history_lock);

    // show full history
    int start = (r->history_next - r->history_count + HISTORY_SIZE) % HISTORY_SIZE;
    for (int i = 0; i < r->history_count; i++) {
        udp_socket_write(sd, addr, r->history[start],
                         strlen(r->history[start]) + 1);
        start = (start + 1) % HISTORY_SIZE;
    }

    pthread_mutex_unlock(&history_lock);
}


void room_broadcast(room* r, int sd, char* msg) {
    // sends notifications to entire room
    client_node* curr = head;
    while (curr != NULL) {
        if (curr->room == r) {
            udp_socket_write(sd, &curr->address, msg, strlen(msg) + 1);
        }
        curr = curr->next;
    }
}

void list_rooms(struct sockaddr_in* addr, int sd) {
    char out[BUFFER_SIZE];
    size_t len = 0;

    len += snprintf(out + len, sizeof out - len, "msg$ Rooms: ");


    // append all rooms and counts to string before sending
    for (int i = 0; i < num_rooms; i++) {
        if (len >= sizeof out) break;  
        // comma separation: print comma before every element besides the first
        len += snprintf(out + len, sizeof out - len, "%s%s (%d)",
                        i > 0 ? ", " : "",
                         rooms[i].name, rooms[i].num_members);
    }

    udp_socket_write(sd, addr, out, strlen(out) + 1);
}
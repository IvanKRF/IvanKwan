#include "handlers.h"
#include "client_list.h"
#include "rooms.h"

pthread_mutex_t heap_lock = PTHREAD_MUTEX_INITIALIZER;       // protects min-heap

/* HELPER FUNCTIONS */

// true if s is NULL, empty, or only spaces and tabs
static int is_blank(const char* s) {
    return s == NULL || s[strspn(s, " \t")] == '\0';
}


// Trims leading and trailing whitespace in place. Returns the new start (or
// NULL if s is NULL).
static char* trim(char* s) {
    if (s == NULL) return NULL;

    s += strspn(s, " \t\r\n");  // skip leading whitespace

    char* end = s + strlen(s);  // one past the last char
    while (end > s && isspace((unsigned char)end[-1])) {
        end--;  // step back over trailing whitespace
    }
    *end = '\0';
    return s;
}




static handler_result_t conn(const char* name, struct sockaddr_in* address, int sd) {
    if (is_blank(name)) return ERR_EMPTY_NAME;
    if (strlen(name) >= MAX_NAME) return ERR_NAME_TOO_LONG;

    pthread_rwlock_wrlock(&rw);
    // check if address is already connected
    if (find_by_address(address) != NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_ALREADY_CONNECTED;
    }

    // check if name already exists in linkedlist
    if (find_by_name(name) != NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NAME_TAKEN;
    }
   
    client_node *new_node = insert_node(name, address);
    // calloc failed
    if (new_node == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NO_MEMORY;
    }

    new_node->room = lobby();
    lobby()->num_members++;

    char out[BUFFER_SIZE];

    // update client side on new room
    snprintf(out, BUFFER_SIZE, "room$ %s", LOBBY_NAME);
    udp_socket_write(sd, address, out, strlen(out) + 1);

    // add client to min-heap
    pthread_mutex_lock(&heap_lock);
    heap_insert(new_node);
    pthread_mutex_unlock(&heap_lock);

    // send confirmation

    snprintf(out, BUFFER_SIZE,
             "msg$ Hi %s, you have successfully connected to the chat",
             name);
    udp_socket_write(sd, address, out, strlen(out) + 1);
    room_send_history(new_node->room, address, sd);

    // broadcast join notification to lobby
    snprintf(out, BUFFER_SIZE, "msg$ %s joined", name);

    room_broadcast(lobby(), sd, out);

    pthread_rwlock_unlock(&rw);

    return OK;
}

static handler_result_t rename_client(struct sockaddr_in* address,
                               char* new_name) {

    if (is_blank(new_name)) return ERR_EMPTY_NAME;
    if (strlen(new_name) >= MAX_NAME) return ERR_NAME_TOO_LONG;

    pthread_rwlock_wrlock(&rw);


    client_node* node = find_by_address(address);

    // check that client is connected
    if (node == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NOT_CONNECTED;
    }

    if (strcmp(new_name, node->name) == 0) {
        pthread_rwlock_unlock(&rw);
        return ERR_SAME_NAME;
    }

    // check if name already exists in linkedlist
    if (find_by_name(new_name) != NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NAME_TAKEN;
    }

    // update mute list of all nodes
    update_all_mute_list(node, new_name);

    strcpy(node->name, new_name);

    pthread_rwlock_unlock(&rw);
    return OK;
}


static handler_result_t disconn(struct sockaddr_in *address, int sd) {
    pthread_rwlock_wrlock(&rw);
    client_node* node = find_by_address(address);
    if (node == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NOT_CONNECTED;
    }

    room *rm = node->room;

    // build leaving message before node is freed
    char out[BUFFER_SIZE];
    snprintf(out, BUFFER_SIZE, "msg$ %s left", node->name);

    // remove client from heap BEFORE node freed
    pthread_mutex_lock(&heap_lock);
    heap_remove(node);
    pthread_mutex_unlock(&heap_lock);


    update_all_mute_list(node, NULL);
    remove_client(node);

    // announce to room that client has left
    room_broadcast(rm, sd, out);
    // update room count
    rm->num_members--;
    pthread_rwlock_unlock(&rw);

    // confirmation message
    char msg[] = "bye$ Disconnected. Bye!";
    udp_socket_write(sd, address, msg, strlen(msg) + 1);
    

    return OK;
}

static handler_result_t kick(struct sockaddr_in* address, char *target_name, int sd) {
    if (is_blank(target_name)) return ERR_TARGET_NOT_FOUND;

    pthread_rwlock_wrlock(&rw);
    client_node* node = find_by_address(address);
    
    // check that client is connected
    if (node == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NOT_CONNECTED;
    }


    // only admin can kick
    if (ntohs(node->address.sin_port) != ADMIN_PORT) {
        pthread_rwlock_unlock(&rw);
        return ERR_NOT_ADMIN;
    }
    
    client_node* target_node = find_by_name(target_name);
    
    // check that kick target exists
    if (target_node == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_TARGET_NOT_FOUND;
    }

    // cannot kick self
    if (target_node == node) {
        pthread_rwlock_unlock(&rw);
        return ERR_SELF;
    }
    // send kick notification to recipient
    char target_msg[] = "kicked$ You have been removed from the chat";
    udp_socket_write(sd, &target_node->address, target_msg, strlen(target_msg) + 1);

    // send kick notification to admin
    char admin_msg[BUFFER_SIZE];
    snprintf(admin_msg, sizeof admin_msg, "msg$ You removed %s from the chat",
             target_name);
    udp_socket_write(sd, &node->address, admin_msg, strlen(admin_msg) + 1);

    // build kick notif string
    char broadcast_msg[BUFFER_SIZE];
    snprintf(broadcast_msg, BUFFER_SIZE, 
            "msg$ %s has been removed from the chat",
             target_node->name);
    room *r = target_node->room;

   
    // remove client from heap BEFORE node freed
    pthread_mutex_lock(&heap_lock);
    heap_remove(target_node);
    pthread_mutex_unlock(&heap_lock);

    update_all_mute_list(target_node, NULL);
    remove_client(target_node);

    // update room count
    r->num_members--;


    pthread_rwlock_unlock(&rw);



    // only read lock needed 
    pthread_rwlock_rdlock(&rw);
    // send other clients kick notif    
    room_broadcast(r, sd, broadcast_msg);

    pthread_rwlock_unlock(&rw);

    return OK;
}



static request_t parse_request(const char* req) {
    if (req != NULL) {
        // convert request from string to enum
        if (strcmp(req, "conn") == 0) return CONN;
        if (strcmp(req, "say") == 0) return SAY;
        if (strcmp(req, "sayto") == 0) return SAYTO;
        if (strcmp(req, "mute") == 0) return MUTE;
        if (strcmp(req, "unmute") == 0) return UNMUTE;
        if (strcmp(req, "rename") == 0) return RENAME;
        if (strcmp(req, "disconn") == 0) return DISCONN;
        if (strcmp(req, "kick") == 0) return KICK;
        if (strcmp(req, "ret-ping") == 0) return RET_PING;
        if (strcmp(req, "join") == 0) return JOIN;
        if (strcmp(req, "leave") == 0) return LEAVE;
        if (strcmp(req, "listrooms") == 0) return LISTROOMS;
    }
   
    return UNKNOWN;
}



static handler_result_t send_client(struct sockaddr_in* address, char* name,
                             char* msg, int sd) {
    // check for empty message
    if (is_blank(msg)) return ERR_EMPTY_MSG;
    if (is_blank(name)) return ERR_RECIPIENT_NOT_FOUND;

    pthread_rwlock_rdlock(&rw);

    client_node* sender_node = find_by_address(address);
    // check that client is connected
    if (sender_node == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NOT_CONNECTED;
    }

    client_node* receiver_node = find_by_name(name);
    // check if recipient exists
    if (receiver_node == NULL) {
        // unlock before return
        pthread_rwlock_unlock(&rw);
        return ERR_RECIPIENT_NOT_FOUND;
    }

    // cannot message yourself
    if (receiver_node == sender_node) {
        pthread_rwlock_unlock(&rw);
        return ERR_SELF;
    }

    // add prefix to msg
    char out[BUFFER_SIZE];
    snprintf(out, BUFFER_SIZE, "received_dm$ %s: %s", sender_node->name, msg);

    // only send if sender has not been muted
    if (!is_muted(receiver_node, sender_node->name)) {
        udp_socket_write(sd, &receiver_node->address, out, strlen(out) + 1);
    }

    snprintf(out, BUFFER_SIZE, "sent_dm$ %s: %s", receiver_node->name, msg);
    // send message back to sender as log
    udp_socket_write(sd, &sender_node->address, out, strlen(out) + 1);

    pthread_rwlock_unlock(&rw);
    return OK;
}

static handler_result_t send_all(struct sockaddr_in* address, char* msg,
                          int sd) {
    // check for empty message
    if (is_blank(msg)) return ERR_EMPTY_MSG;

    pthread_rwlock_rdlock(&rw);

    client_node* sender_node = find_by_address(address);
    // check that client is connected
    if (sender_node == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NOT_CONNECTED;
    }

    // add prefix to msg
    char out[BUFFER_SIZE];
    snprintf(out, BUFFER_SIZE, "msg$ %s: %s", sender_node->name, msg);

    client_node* curr = head;
    while (curr != NULL) {
        // send to room only
        if (curr->room == sender_node->room) {
            // only send if receiver not muted by sender
            if (!is_muted(curr, sender_node->name)) {
                udp_socket_write(sd, &curr->address, out, strlen(out) + 1);
            }
        }
        curr = curr->next;
    }

    // add broadcast to history
    room_add_history(sender_node->room, out);

    pthread_rwlock_unlock(&rw);


    return OK;
}


static handler_result_t mute(struct sockaddr_in* address, char* mute_name, int sd) {
    if (is_blank(mute_name)) return ERR_TARGET_NOT_FOUND;
    
    pthread_rwlock_wrlock(&rw);

    client_node* node = find_by_address(address);

    // check that client is connected
    if (node == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NOT_CONNECTED;
    }

    // check that mute target exists
    if (find_by_name(mute_name) == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_TARGET_NOT_FOUND;
    }

    // cannot mute self
    if (strcmp(mute_name, node->name) == 0) {
        pthread_rwlock_unlock(&rw);
        return ERR_SELF;
    }

    // check that mute list has space
    if (node->num_muted == MAX_MUTED) {
        pthread_rwlock_unlock(&rw);
        return ERR_MUTE_LIST_FULL;
    }

    // check if already muted
    if (is_muted(node, mute_name)) {
        pthread_rwlock_unlock(&rw);
        return ERR_ALREADY_MUTED;
    }

    
    strcpy(node->muted[node->num_muted], mute_name);
    node->num_muted++;

    // send confirmation back to client
    char out[BUFFER_SIZE];
    snprintf(out, BUFFER_SIZE, "muted$ %s", mute_name);    
    udp_socket_write(sd, address, out, strlen(out) + 1);

    pthread_rwlock_unlock(&rw);
    return OK;
}



static handler_result_t join_room(struct sockaddr_in* address, char* room_name, int sd) {
    if (is_blank(room_name)) {
        return ERR_EMPTY_ROOM_NAME;
    }

    if (strlen(room_name) >= MAX_NAME) {
        return ERR_ROOM_NAME_TOO_LONG;
    }

    pthread_rwlock_wrlock(&rw);

    client_node* node = find_by_address(address);

    // check that client is connected
    if (node == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NOT_CONNECTED;
    }
    room* rm = find_or_create_room(room_name);

    if (rm == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_MAX_ROOMS_REACHED;
    }

    if (rm == node->room) {
        pthread_rwlock_unlock(&rw);
        return ERR_SAME_ROOM;
    }

    
    // broadcast that client is leaving old room
    char out[BUFFER_SIZE];
    snprintf(out, BUFFER_SIZE, "msg$ %s left", node->name);

    room_broadcast(node->room, sd, out);

    node->room->num_members--;

    node->room = rm;
    rm->num_members++;

    // update client side on new room
    snprintf(out, BUFFER_SIZE, "room$ %s", rm->name);
    udp_socket_write(sd, address, out, strlen(out) + 1);
    

    // show room history
    room_send_history(rm, address, sd);

    // broadcast join notification to room
    snprintf(out, BUFFER_SIZE, "msg$ %s joined", node->name);

    room_broadcast(rm, sd, out);


    pthread_rwlock_unlock(&rw);

    return OK;
}




static handler_result_t unmute(struct sockaddr_in* address, char* mute_name, int sd) {
    if (is_blank(mute_name)) {
        return ERR_TARGET_NOT_FOUND;
    }

    pthread_rwlock_wrlock(&rw);

    client_node* node = find_by_address(address);

    // check that client is connected
    if (node == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NOT_CONNECTED;
    }

    // cannot mute self
    if (strcmp(mute_name, node->name) == 0) {
        pthread_rwlock_unlock(&rw);
        return ERR_SELF;
    }

    // look for name in muted list
    int found = 0;
    for (int i = 0; i < node->num_muted; i++) {
        if (strcmp(node->muted[i], mute_name) == 0) {
            if (i != node->num_muted - 1) {
                // shift last element of muted list up if there are multiple elements
                // does nothing if last element is removed
                strcpy(node->muted[i], node->muted[node->num_muted - 1]);
            }
            found = 1;
            break;
        }
    }
    if (!found)  {
        pthread_rwlock_unlock(&rw);
        return ERR_NOT_MUTED;
    } 

    // decrement num_muted
    node->num_muted--;

    // send confirmation back to client
    char out[BUFFER_SIZE];
    snprintf(out, BUFFER_SIZE, "unmuted$ %s", mute_name);
    udp_socket_write(sd, address, out, strlen(out) + 1);

    pthread_rwlock_unlock(&rw);
    return OK;
}

static handler_result_t show_room_list(struct sockaddr_in* address, int sd) {
    pthread_rwlock_rdlock(&rw);

    client_node* node = find_by_address(address);

    // check that client is connected
    if (node == NULL) {
        pthread_rwlock_unlock(&rw);
        return ERR_NOT_CONNECTED;
    }
    list_rooms(address, sd);


    pthread_rwlock_unlock(&rw);

    return OK;
}



handler_result_t handle_request(char client_request[BUFFER_SIZE],
                   struct sockaddr_in* client_address, int sd) {
    char* saveptr;  // holds the position between calls

    // update client activity
    handler_result_t rc = ERR_INVALID_REQUEST;
    // strtok_r for threaded code
    char* req = strtok_r(client_request, "$", &saveptr);
    char* content = trim(strtok_r(NULL, "", &saveptr));  // empty delimiter set, so it returns the rest
    switch (parse_request(req)) {
        case CONN:
            // Add the new client (IP, port, name) to the shared linked list;
            // reply with confirmation.
            rc = conn(content, client_address, sd);
            break;

        case SAY:
            // Broadcast the message to all connected clients.
            rc = send_all(client_address, content, sd);
            break;  

        case SAYTO: {
            // Send the message only to the specified recipient.
            char* recipient = strtok_r(content, " \t", &saveptr);
            char* msg = trim(strtok_r(NULL, "", &saveptr));
            rc = send_client(client_address, recipient, msg, sd);
            break;
        }

        case DISCONN:
            // Remove the client from the linked list;
            // confirm disconnection.
            rc = disconn(client_address, sd);
            break;

        case MUTE:
            // Record that messages from the specified client should be ignored
            // for this requester.
            rc = mute(client_address, content, sd);
            break;

        case UNMUTE:
            // Remove the mute setting so messages are received again.
            rc = unmute(client_address, content, sd);
            break;

        case RENAME:
            // Update the client’s name in the linked list; confirm the change.
            rc = rename_client(client_address, content);
            // confirmation
            if (rc == OK) {
                char msg[BUFFER_SIZE];
                snprintf(msg, BUFFER_SIZE, "msg$ You are now known as %s", content);
                udp_socket_write(sd, client_address, msg, strlen(msg) + 1);
            }
            break;

        case KICK:
            // (Admin only) Remove the specified client and notify them;
            // broadcast removal.

            rc = kick(client_address, content, sd);
            break;

        case RET_PING:
            rc = OK;
            break;

        case JOIN:
            rc = join_room(client_address, content, sd);
            break;

        case LEAVE:
            // leaving room is same as joining lobby
            rc = join_room(client_address, LOBBY_NAME, sd);
            if (rc == ERR_SAME_ROOM)
                rc = ERR_LEAVING_LOBBY;  // already in the lobby
            break;

        case LISTROOMS:
            rc = show_room_list(client_address, sd);
            break;

        default:
            break;

    }

    // update client activity on heap
    pthread_rwlock_rdlock(&rw);
    client_node *node = find_by_address(client_address);
    if (node != NULL) {
        pthread_mutex_lock(&heap_lock);
        heap_touch(node);
        pthread_mutex_unlock(&heap_lock);
    }
    
    pthread_rwlock_unlock(&rw);


    return rc;
}



void inactive_remove(struct sockaddr_in *address, int sd) {
    pthread_rwlock_wrlock(&rw);

    client_node *node = find_by_address(address);
    if (node == NULL) {
        pthread_rwlock_unlock(&rw);
        return;
    }
    // send kick notifications
    char target_msg[] = "bye$ You have been removed from the chat due to inactivity";
    udp_socket_write(sd, &node->address, target_msg,
                              strlen(target_msg) + 1);

    // build kick notif string
    char broadcast_msg[BUFFER_SIZE];
    snprintf(broadcast_msg, BUFFER_SIZE,
             "msg$ %s has been removed from the chat due to inactivity", node->name);

    room* rm = node->room;
    
    // update heap
    pthread_mutex_lock(&heap_lock);
    heap_remove(node);
    pthread_mutex_unlock(&heap_lock);

    update_all_mute_list(node, NULL);
    remove_client(node);

    rm->num_members--;
    pthread_rwlock_unlock(&rw);

    // only read lock needed
    pthread_rwlock_rdlock(&rw);
    // send other clients kick notif
    room_broadcast(rm, sd, broadcast_msg);
    pthread_rwlock_unlock(&rw);

  
}

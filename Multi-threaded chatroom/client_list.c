#include "client_list.h"

client_node* head = NULL;  // the real definition (only here)
pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;

client_node* insert_node(const char* name, const struct sockaddr_in *address) {
    client_node* new_node = calloc(1, sizeof *new_node);

    // calloc failed
    if (new_node == NULL) {
        return NULL;
    }

    snprintf(new_node->name, sizeof new_node->name, "%s", name);
    new_node->address = *address;
    new_node->last_active = time(NULL);

    // insert at head for O(1), client order doesnt matter

    new_node->next = head;
    if (head != NULL) head->prev = new_node;
    head = new_node;

    
    return new_node;
}

client_node* find_by_name(const char* name) {
    // caller must hold rw lock
    client_node* curr = head;
    while (curr != NULL && strcmp(curr->name, name)) {
        curr = curr->next;
    }
    return curr;
}

static int same_addr(const struct sockaddr_in *a, const struct sockaddr_in *b) {
    return a->sin_port == b->sin_port &&
           a->sin_addr.s_addr == b->sin_addr.s_addr;
}

client_node* find_by_address(const struct sockaddr_in *address) {
    // caller must hold rw lock
    client_node* curr = head;
    while (curr != NULL && !same_addr(&curr->address, address)) {
        curr = curr->next;
    }

    return curr;
}

void print_node(client_node *node) {
    char ip[INET_ADDRSTRLEN];

    printf("Name: %s Port: %d IP: %s", node->name,
           ntohs(node->address.sin_port),  // port
           inet_ntop(AF_INET, &node->address.sin_addr, ip,
                     sizeof ip)  // ip
    );
}

void remove_client(client_node *node) {
    if (node->prev == NULL) {
        // special case for removing at head
        head = node->next;
        if (head != NULL) head->prev = NULL;
    } else if (node->next == NULL) {
        // special case for removing at tail
        node->prev->next = NULL;
    } else {
        node->prev->next = node->next;
        node->next->prev = node->prev;
    }
    free(node);
}

void update_all_mute_list(client_node *node, char *new_name) {
    // update all nodes mute list with new value
    client_node* curr = head;
    while (curr != NULL) {
        for (int i = 0; i < curr->num_muted; i++) {
            if (strcmp(node->name, curr->muted[i]) == 0) {
                if (new_name == NULL) {
                    // null represents removal
                    if (i != curr->num_muted - 1) {
                        // shift last element up if last element not removed
                        strcpy(curr->muted[i],
                               curr->muted[curr->num_muted - 1]);
                    }
                    curr->num_muted--;
                } else {
                    strcpy(curr->muted[i], new_name);
                }
                break;
            }
        }

        curr = curr->next;
    }
}

int is_muted(client_node *node, char *name) {
    for (int i = 0; i < node->num_muted; i++) {
        if (strcmp(node->muted[i], name) == 0) {
            return 1;
        }
    }
    return 0;
}
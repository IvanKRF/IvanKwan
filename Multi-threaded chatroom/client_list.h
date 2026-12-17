// client_list.h
#ifndef CLIENT_LIST_H  // include guard: stops this file being included twice
#define CLIENT_LIST_H

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "udp.h"

#define MAX_NAME 32
#define MAX_MUTED 20

struct room;  // forward declaration: "this struct exists", defined in rooms.h


typedef struct client_node {
    char name[MAX_NAME];
    char muted[MAX_MUTED][MAX_NAME];
    int num_muted;
    int heap_idx; // keep heap_idx for faster lookup
    int pinged;
    struct room *room; // room the client is in
    time_t last_active;
    struct sockaddr_in address;  // contains ip and port
    struct client_node* next;
    struct client_node* prev;  // doubly linked list
} client_node;


extern client_node* head; 
extern pthread_rwlock_t rw;

// caller must hold rw for all of these
client_node *find_by_name(const char *name);
client_node *find_by_address(const struct sockaddr_in* address);
client_node *insert_node(const char* name, const struct sockaddr_in* address) ;
void remove_client(client_node * node);
void print_node(client_node * node);
void update_all_mute_list(client_node * node, char* new_name);
int is_muted(client_node * node, char* name);

#endif
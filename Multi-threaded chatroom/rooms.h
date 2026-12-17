#ifndef ROOMS_H
#define ROOMS_H

#include "client_list.h"  // MAX_NAME, BUFFER_SIZE, struct sockaddr_in

#define MAX_ROOMS 128
#define HISTORY_SIZE 15  // move this here from handlers.h
#define LOBBY_NAME "lobby"



typedef struct room {
    char name[MAX_NAME];
    char history[HISTORY_SIZE][BUFFER_SIZE];
    int history_next;  
    int history_count; 
    int num_members;
} room;

extern room rooms[MAX_ROOMS];
extern int num_rooms;


void rooms_init(void);

// caller must hold rw
room* lobby(void);
room* find_room(const char* name);
room* find_or_create_room(const char* name);  // NULL if the table is full


// lock history lock internally
void room_add_history(room* r, const char* msg);
void room_send_history(room* r, struct sockaddr_in* addr, int sd);
void room_broadcast(room* r, int sd, char* msg);
void list_rooms(struct sockaddr_in* addr, int sd);

#endif

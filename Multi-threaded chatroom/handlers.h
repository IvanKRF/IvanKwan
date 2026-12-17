#ifndef HANDLERS_H
#define HANDLERS_H

#include <ctype.h>
#include <netinet/in.h>
#include "client_list.h"
#include "min_heap.h"

#define ADMIN_PORT 6666


extern pthread_mutex_t heap_lock;

typedef enum {
    CONN,
    SAY,
    SAYTO,
    MUTE,
    UNMUTE,
    RENAME,
    DISCONN,
    KICK,
    RET_PING,
    JOIN,
    LEAVE,
    UNKNOWN,
    LISTROOMS
} request_t;

// error types
typedef enum {
    OK,
    ERR_NAME_TOO_LONG,
    ERR_NAME_TAKEN,
    ERR_ALREADY_CONNECTED,
    ERR_NO_MEMORY,
    ERR_NAME_NOT_FOUND,
    ERR_NOT_CONNECTED,
    ERR_RECIPIENT_NOT_FOUND,
    ERR_NOT_MUTED,
    ERR_ALREADY_MUTED,
    ERR_EMPTY_NAME,
    ERR_TARGET_NOT_FOUND,
    ERR_INVALID_REQUEST,
    ERR_SAME_NAME,
    ERR_EMPTY_MSG,
    ERR_NOT_ADMIN,
    ERR_MUTE_LIST_FULL,
    ERR_SELF,
    ERR_MAX_ROOMS_REACHED,
    ERR_EMPTY_ROOM_NAME,
    ERR_SAME_ROOM,
    ERR_LEAVING_LOBBY,
    ERR_ROOM_NAME_TOO_LONG
} handler_result_t;

handler_result_t handle_request(char client_request[BUFFER_SIZE],
                                struct sockaddr_in* client_address, int sd);

void inactive_remove(struct sockaddr_in* address, int sd);

#endif

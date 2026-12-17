#ifndef MIN_HEAP_H
#define MIN_HEAP_H

#include <time.h>
#include "client_list.h"

#define INACTIVITY_LIMIT 300 // 5 mins
#define PING_TIMEOUT 5  // must return ping within 5s

// caller must hold lock;
int heap_insert(client_node* node);
client_node* heap_peek(void);
void heap_remove(client_node* node);
void heap_touch(client_node* node);

#endif
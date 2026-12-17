#include "min_heap.h"


static client_node** heap = NULL;
static int heap_size = 0;
static int heap_capacity = 0;


static int parent(int i) {
    return (i - 1) / 2;
};
static int left(int i) {
    return (2*i) + 1;
};
static int right(int i) {
    return (2*i) + 2;
};

static void swap(int i, int j) {
    client_node *tmp = heap[i];
    heap[i] = heap[j];
    heap[j] = tmp;
    heap[j]->heap_idx = j;
    heap[i]->heap_idx = i;
};

static void sift_up(int i) {
    while (i > 0 && heap[i]->last_active < heap[parent(i)]->last_active) {
        swap(i, parent(i));
        i = parent(i);
    }   
};

static void sift_down(int i) {
    // min_heapify
    int l = left(i);
    int r = right(i);

    int smallest = i;

    if (l < heap_size && heap[l]->last_active < heap[smallest]->last_active)
        smallest = l;
    if (r < heap_size && heap[r]->last_active < heap[smallest]->last_active)
        smallest = r;
    if (smallest != i) {
        swap(i, smallest);
        sift_down(smallest);
    }
};

int heap_insert(client_node *node) {
    // 0 on success, -1 if realloc fails
    if (heap_size == heap_capacity) {
        // heap starts at size 0, doubles each time
        int new_cap = (heap_capacity == 0) ? 16: heap_capacity * 2;
        client_node  **tmp = realloc(heap, new_cap * sizeof *heap);
        if (tmp == NULL) {
            // out of memory
            return -1;
        } 
        heap = tmp;
        heap_capacity = new_cap;
    }  
    heap[heap_size] = node;
    node->heap_idx = heap_size;
    sift_up(heap_size);
    heap_size++;
    return 0;
};

client_node* heap_peek(void) {
    // smallest value (assume size > 0)
    if (heap_size > 0)  return heap[0];
    return NULL;
};

void heap_remove(client_node *node) {
    int i = node->heap_idx;
    // remove item at index i
    // replace with last element
    heap[i] = heap[heap_size-1];
    heap[i]->heap_idx = i;
    heap_size--;
    
    if (i < heap_size) {
        sift_down(i);
        sift_up(i);
    }
};
   

void heap_touch(client_node *node) {
    time_t now = time(NULL);
    node->last_active = now;

    // reset pinged status
    node->pinged = 0;
    sift_down(node->heap_idx);
}


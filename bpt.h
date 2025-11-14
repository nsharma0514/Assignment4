#ifndef BPT_H
#define BPT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct BPTNode BPTNode;

typedef struct {
    int order;          // B+ tree order m (max children per internal node)
    BPTNode *root;
} BPTree;

struct BPTNode {
    int is_leaf;
    int num_keys;
    int *keys;          // size: order (internal max m-1 keys, leaf same bound)
    BPTNode **ptrs;     // internal: children (size m), leaf: unused except next
    char **values;      // leaf only: parallel array to keys
    BPTNode *parent;    // parent pointer for upward propagation
    BPTNode *next;      // leaf-level linked list (only valid for leaves)
};

// API
BPTree* bpt_create(int order);
void    bpt_destroy(BPTree *t);

int     bpt_insert(BPTree *t, int key, const char *value);
char*   bpt_search(BPTree *t, int key);
void    bpt_print(BPTree *t);

#ifdef __cplusplus
}
#endif
#endif // BPT_H

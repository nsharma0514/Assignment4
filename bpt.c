#include "bpt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

// ===== Utilities =====
static void* xmalloc(size_t n) { void *p = malloc(n); if (!p) { perror("malloc"); exit(1);} return p; }
static char* xstrdup(const char *s) { if (!s) return NULL; char *p = strdup(s); if (!p) { perror("strdup"); exit(1);} return p; }

static int max_keys(int order) { return order - 1; }          // per node
static int max_children(int order) { return order; }          // internal

static int key_lower_bound(const int *a, int n, int key) {
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = lo + (hi - lo)/2;
        if (a[mid] < key) lo = mid + 1;
        else hi = mid;
    }
    return lo; // first position where key <= a[pos]
}

// ===== Node/Tree allocation =====
static BPTNode* alloc_node(int order, int is_leaf) {
    BPTNode *n = (BPTNode*)xmalloc(sizeof(BPTNode));
    n->is_leaf = is_leaf;
    n->num_keys = 0;
    n->keys = (int*)xmalloc(sizeof(int) * order);          // room for temporary overflow usage
    n->ptrs = (BPTNode**)xmalloc(sizeof(BPTNode*) * (order + 1)); // internal children capacity (order+1 for split staging)
    n->values = is_leaf ? (char**)xmalloc(sizeof(char*) * order) : NULL;
    n->parent = NULL;
    n->next = NULL;
    for (int i=0;i<order+1;i++) n->ptrs[i] = NULL;
    if (is_leaf) for (int i=0;i<order;i++) n->values[i] = NULL;
    return n;
}

static void free_node(BPTNode *n, int order) {
    if (!n) return;
    if (n->is_leaf) {
        for (int i=0;i<n->num_keys;i++) free(n->values[i]);
        free(n->values);
    }
    free(n->keys);
    free(n->ptrs);
    free(n);
}

static void destroy_subtree(BPTNode *n, int order) {
    if (!n) return;
    if (!n->is_leaf) {
        for (int i=0;i<=n->num_keys;i++) destroy_subtree(n->ptrs[i], order);
    }
    free_node(n, order);
}

// ===== Core helpers =====
static BPTNode* find_leaf(BPTree *t, int key) {
    BPTNode *n = t->root;
    if (!n) return NULL;
    while (!n->is_leaf) {
        int i = key_lower_bound(n->keys, n->num_keys, key);
        // If key < keys[i], go left child i; else i == num_keys => rightmost child
        n = n->ptrs[i];
    }
    return n;
}

static int leaf_find_pos(BPTNode *leaf, int key, int *found) {
    int pos = key_lower_bound(leaf->keys, leaf->num_keys, key);
    if (found) *found = (pos < leaf->num_keys && leaf->keys[pos] == key);
    return pos;
}

static void insert_into_leaf_no_split(BPTNode *leaf, int order, int key, const char *value) {
    int found = 0;
    int pos = leaf_find_pos(leaf, key, &found);
    if (found) { // replace
        free(leaf->values[pos]);
        leaf->values[pos] = xstrdup(value);
        return;
    }
    for (int i = leaf->num_keys; i > pos; --i) {
        leaf->keys[i] = leaf->keys[i-1];
        leaf->values[i] = leaf->values[i-1];
    }
    leaf->keys[pos] = key;
    leaf->values[pos] = xstrdup(value);
    leaf->num_keys++;
}

static void set_parent(BPTNode *n, BPTNode *p) {
    if (!n) return;
    n->parent = p;
}

static void insert_into_parent(BPTree *t, BPTNode *left, int key, BPTNode *right);

// Split a full leaf (num_keys == max_keys(order) + 1 after staging), return promoted key and new right node
static void split_leaf_and_insert(BPTree *t, BPTNode *leaf, int key, const char *value) {
    int order = t->order;
    // Stage: copy existing keys/vals plus new (key,value) into temp arrays
    int cap = max_keys(order) + 1; // temporary capacity to hold overflow
    int *temp_keys = (int*)xmalloc(sizeof(int) * (cap + 1));
    char **temp_vals = (char**)xmalloc(sizeof(char*) * (cap + 1));
    int i, j;
    // merge existing + new in sorted order
    int pos = key_lower_bound(leaf->keys, leaf->num_keys, key);
    // Copy left part
    for (i=0; i<pos; ++i) { temp_keys[i] = leaf->keys[i]; temp_vals[i] = leaf->values[i]; }
    // New
    temp_keys[pos] = key; temp_vals[pos] = xstrdup(value);
    // Right part
    for (i=pos, j=pos+1; i<leaf->num_keys; ++i, ++j) { temp_keys[j] = leaf->keys[i]; temp_vals[j] = leaf->values[i]; }

    int total = leaf->num_keys + 1;
    int split = total / 2; // left count

    // Create new right leaf
    BPTNode *right = alloc_node(order, 1);
    right->parent = leaf->parent;

    // Left leaf keeps first 'split' pairs
    leaf->num_keys = 0;
    for (i=0; i<split; ++i) {
        leaf->keys[i] = temp_keys[i];
        leaf->values[i] = temp_vals[i];
        leaf->num_keys++;
    }
    // Right leaf gets the remainder
    for (i=split; i<total; ++i) {
        right->keys[right->num_keys] = temp_keys[i];
        right->values[right->num_keys] = temp_vals[i];
        right->num_keys++;
    }

    // Link leaves
    right->next = leaf->next;
    leaf->next = right;

    int promote_key = right->keys[0];

    free(temp_keys);
    free(temp_vals);

    // Insert promote_key into parent between leaf and right
    insert_into_parent(t, leaf, promote_key, right);
}

static void insert_into_internal_no_split(BPTNode *n, int order, int left_index_plus_one, int key, BPTNode *right_child) {
    // Insert key at position left_index_plus_one-1, shift keys and children to the right
    int kpos = left_index_plus_one - 1;
    for (int i = n->num_keys; i > kpos; --i) {
        n->keys[i] = n->keys[i-1];
    }
    for (int i = n->num_keys + 1; i > left_index_plus_one; --i) {
        n->ptrs[i] = n->ptrs[i-1];
    }
    n->keys[kpos] = key;
    n->ptrs[left_index_plus_one] = right_child;
    n->num_keys++;
    if (right_child) right_child->parent = n;
}

// Split a full internal node after inserting (staged), promote middle key
static void split_internal_and_insert(BPTree *t, BPTNode *n, int left_index_plus_one, int key, BPTNode *right_child) {
    int order = t->order;
    int mk = max_keys(order);

    // Temp arrays to stage keys/children (size mk+1 keys, mk+2 children)
    int *tk = (int*)xmalloc(sizeof(int)*(mk+1));
    BPTNode **tc = (BPTNode**)xmalloc(sizeof(BPTNode*)*(mk+2));
    int i, j;

    // Merge existing + new into temp
    int kpos = left_index_plus_one - 1;
    for (i=0; i<kpos; ++i) tk[i] = n->keys[i];
    tk[kpos] = key;
    for (i=kpos; i<n->num_keys; ++i) tk[i+1] = n->keys[i];

    for (i=0; i<left_index_plus_one; ++i) tc[i] = n->ptrs[i];
    tc[left_index_plus_one] = right_child;
    for (i=left_index_plus_one; i<=n->num_keys; ++i) tc[i+1] = n->ptrs[i];

    int total_keys = n->num_keys + 1;
    int mid = total_keys/2; // promote this key

    int promote_key = tk[mid];

    // Left node keeps [0 .. mid-1] keys and [0 .. mid] children
    BPTNode *right = alloc_node(order, 0);
    right->parent = n->parent;

    // Rebuild left
    n->num_keys = 0;
    for (i=0; i<mid; ++i) {
        n->keys[i] = tk[i];
        n->num_keys++;
    }
    for (i=0; i<=mid; ++i) {
        n->ptrs[i] = tc[i];
        if (n->ptrs[i]) n->ptrs[i]->parent = n;
    }
    // Clear remaining child slots (not strictly required)
    for (i=mid+1; i<=mk; ++i) n->ptrs[i] = NULL;

    // Build right: keys (mid+1 .. end), children (mid+1 .. end)
    for (i=mid+1; i<total_keys; ++i) {
        right->keys[right->num_keys] = tk[i];
        right->num_keys++;
    }
    int child_count_right = right->num_keys + 1;
    for (i=0; i<child_count_right; ++i) {
        right->ptrs[i] = tc[mid+1+i];
        if (right->ptrs[i]) right->ptrs[i]->parent = right;
    }

    free(tk); free(tc);

    // Push promote_key between (n, right)
    insert_into_parent(t, n, promote_key, right);
}

static int child_index_in_parent(BPTNode *parent, BPTNode *child) {
    int i;
    for (i=0; i<=parent->num_keys; ++i) if (parent->ptrs[i] == child) return i;
    return -1;
}

static void insert_into_parent(BPTree *t, BPTNode *left, int key, BPTNode *right) {
    if (!left->parent) {
        // Create new root
        BPTNode *root = alloc_node(t->order, 0);
        root->keys[0] = key;
        root->ptrs[0] = left;
        root->ptrs[1] = right;
        root->num_keys = 1;
        left->parent = root;
        right->parent = root;
        t->root = root;
        return;
    }
    BPTNode *parent = left->parent;
    int li = child_index_in_parent(parent, left);
    assert(li >= 0);
    if (parent->num_keys < max_keys(t->order)) {
        insert_into_internal_no_split(parent, t->order, li+1, key, right);
        return;
    }
    // Need to split internal
    split_internal_and_insert(t, parent, li+1, key, right);
}

// ===== Public API =====
BPTree* bpt_create(int order) {
    if (order < 3) order = 3;
    BPTree *t = (BPTree*)xmalloc(sizeof(BPTree));
    t->order = order;
    // Start with an empty leaf root
    t->root = alloc_node(order, 1);
    return t;
}

void bpt_destroy(BPTree *t) {
    if (!t) return;
    destroy_subtree(t->root, t->order);
    free(t);
}

int bpt_insert(BPTree *t, int key, const char *value) {
    if (!t || !t->root || !value) return -1;
    BPTNode *leaf = find_leaf(t, key);
    if (!leaf) { // tree empty? Create leaf root
        t->root = alloc_node(t->order, 1);
        leaf = t->root;
    }
    // If leaf has space
    if (leaf->num_keys < max_keys(t->order)) {
        insert_into_leaf_no_split(leaf, t->order, key, value);
        return 0;
    }
    // Otherwise perform split with insertion
    split_leaf_and_insert(t, leaf, key, value);
    return 0;
}

char* bpt_search(BPTree *t, int key) {
    if (!t || !t->root) return NULL;
    BPTNode *leaf = find_leaf(t, key);
    if (!leaf) return NULL;
    int found = 0;
    int pos = leaf_find_pos(leaf, key, &found);
    if (!found) return NULL;
    return xstrdup(leaf->values[pos]);
}

static BPTNode* leftmost_leaf(BPTree *t) {
    if (!t || !t->root) return NULL;
    BPTNode *n = t->root;
    while (n && !n->is_leaf) n = n->ptrs[0];
    return n;
}

void bpt_print(BPTree *t) {
    BPTNode *leaf = leftmost_leaf(t);
    if (!leaf) { printf("(empty)\n"); return; }
    while (leaf) {
        for (int i=0;i<leaf->num_keys;i++) {
            printf("[%d:%s] ", leaf->keys[i], leaf->values[i]);
        }
        leaf = leaf->next;
    }
    printf("\n");
}

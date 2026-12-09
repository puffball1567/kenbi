// @koichiro file
// REFERENCE COUNTING: bytes copied or written over storage that holds pointers to counted
// objects. A copy holds its pointer without a share, and an overwritten pointer loses the one
// it held; koichiro does not follow shares through such a call, so it is reported — for an object
// with pointers inside it and for a table of pointers alike. Storage nothing was stored into
// yet may be cleared.
#include <stdlib.h>
#include <string.h>

// @allocator rc::heap { alloc: malloc calloc, free: free }
// @refcounted Buf { count: refs, retain: buf_retain, release: buf_release }
typedef struct Buf { int refs; int len; } Buf;
typedef struct Arr { Buf **table; int entries; } Arr;
typedef struct Holder { Buf *buf; int n; } Holder;

void buf_retain(Buf *b) { b->refs++; }
// @frees(b)
void buf_release(Buf *b) { if (--b->refs == 0) free(b); }

void table_moved(Arr *a, int i) {      // the pointer at `i` is overwritten
    memmove(&a->table[i], &a->table[i + 1], (a->entries - i - 1) * sizeof(Buf *));   //EXPECT COUNT_UNPROVEN
    a->entries--;
}
void table_copied(Buf **dst, Buf **src, int n) {   // the copies hold no shares
    memcpy(dst, src, n * sizeof(Buf *));   //EXPECT COUNT_UNPROVEN
}
void object_copied(Holder *dst, const Holder *src) {
    memcpy(dst, src, sizeof(Holder));   //EXPECT COUNT_UNPROVEN
}
void table_cleared(Arr *a) {           // every pointer in the table is overwritten
    memset(a->table, 0, a->entries * sizeof(Buf *));   //EXPECT COUNT_UNPROVEN
}
void object_cleared(Holder *h) {
    memset(h, 0, sizeof(Holder));   //EXPECT COUNT_UNPROVEN
}
// @owns
Holder *new_holder(void) {             // ok: nothing was stored in the new object yet
    Holder *h = malloc(sizeof(Holder));
    if (!h) return NULL;
    memset(h, 0, sizeof(Holder));
    return h;
}
int local_cleared(void) {              // ok: a local nothing was stored in
    Holder h;
    memset(&h, 0, sizeof h);
    return h.n;
}
void plain_bytes(char *dst, const char *src, int n) {   // ok: no counted pointers
    memcpy(dst, src, n);
}

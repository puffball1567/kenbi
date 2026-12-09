// @koichiro file
// REFERENCE COUNTING: storage that holds pointers to counted objects may be deallocated only
// when each of them has given up its share — released, or known to be null. Deallocating it
// with a pointer still in place loses that share, as overwriting the pointer would.
#include <stdlib.h>

// @allocator rc::heap { alloc: malloc calloc, free: free }
// @refcounted Buf { count: refs, retain: buf_retain, release: buf_release }
typedef struct Buf { int refs; int len; } Buf;
typedef struct Holder { Buf *buf; int n; } Holder;
typedef struct Pair { Buf *first; Buf *second; } Pair;
typedef struct Outer { int id; Holder inner; } Outer;
typedef struct Arr { Buf **table; int entries; } Arr;
typedef struct Inline { Buf *slots[4]; } Inline;

void buf_retain(Buf *b) { b->refs++; }
// @frees(b)
void buf_release(Buf *b) { if (--b->refs == 0) free(b); }

// @frees(h)
void forgets(Holder *h) {              // the pointer is never released
    free(h);   //EXPECT COUNT_LEAK
}
// @frees(h)
void releases(Holder *h) {             // ok
    buf_release(h->buf);
    free(h);
}
// @frees(h)
void releases_if_set(Holder *h) {      // ok: null on the other path
    if (h->buf) buf_release(h->buf);
    free(h);
}
// @frees(p)
void forgets_one(Pair *p) {            // `second` is never released
    buf_release(p->first);
    free(p);   //EXPECT COUNT_LEAK
}
// @frees(p)
void releases_both(Pair *p) {          // ok
    buf_release(p->first);
    buf_release(p->second);
    free(p);
}
// @frees(o)
void nested_forgets(Outer *o) {        // a pointer in a member struct
    free(o);   //EXPECT COUNT_LEAK
}
// @frees(o)
void nested_releases(Outer *o) {       // ok
    buf_release(o->inner.buf);
    free(o);
}
// @frees(a.table)
void table_forgets(Arr *a) {           // the elements are never released
    free(a->table);   //EXPECT COUNT_LEAK
}
// @frees(h)
void inline_forgets(Inline *h) {       // an array inside the object
    free(h);   //EXPECT COUNT_LEAK
}
// @frees(h)
void inline_releases(Inline *h) {      // ok
    for (int i = 0; i < 4; i++)
        buf_release(h->slots[i]);
    free(h);
}
int never_stored(void) {               // ok: nothing was stored in the new object
    Holder *h = calloc(1, sizeof(Holder));
    if (!h) return -1;
    free(h);
    return 0;
}
void scope_ends(Buf *b) {              // an automatic holder ends with the function
    Holder h;
    buf_retain(b);
    h.buf = b;
    h.n = 1;
}   //EXPECT COUNT_LEAK

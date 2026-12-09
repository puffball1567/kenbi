// @koichiro file
// REFERENCE COUNTING: a share a function takes on a parameter it borrows is its own. The
// caller's share keeps the object alive for the call; it does not stand in for the one the
// function took, which has to be given back on every path like any other.
#include <stdlib.h>

// @allocator rc::heap { alloc: malloc calloc, free: free }
// @refcounted Buf { count: refs, retain: buf_retain, release: buf_release }
typedef struct Buf { int refs; int len; } Buf;
typedef struct Holder { Buf *buf; } Holder;

// @owns
Buf *buf_new(int len) {
    Buf *b = malloc(sizeof(Buf));
    if (!b) return NULL;
    b->refs = 1;
    b->len = len;
    return b;
}
void buf_retain(Buf *b) { b->refs++; }
// @frees(b)
void buf_release(Buf *b) {
    if (--b->refs == 0) free(b);
}

int never_released(Buf *b) {           // the share taken is never given back
    buf_retain(b);   //EXPECT COUNT_LEAK
    return b->len;
}
int early_return(Buf *b, int limit) {  // given back on one path only
    buf_retain(b);   //EXPECT COUNT_LEAK
    if (b->len > limit) return -1;
    int n = b->len;
    buf_release(b);
    return n;
}
int taken_twice(Buf *b) {              // two taken, one given back
    buf_retain(b);   //EXPECT COUNT_LEAK
    buf_retain(b);
    buf_release(b);
    return b->len;
}
int balanced(Buf *b, int limit) {      // ok
    buf_retain(b);
    if (b->len > limit) { buf_release(b); return -1; }
    int n = b->len;
    buf_release(b);
    return n;
}
void stored(Holder *h, Buf *b) {       // ok: the stored pointer holds the share
    buf_retain(b);
    if (h->buf) buf_release(h->buf);
    h->buf = b;
}
// @owns
Buf *shared_again(Buf *b) {            // ok: the share is returned to the caller
    buf_retain(b);
    return b;
}
void in_a_branch(Buf *b, int keep) {   // taken on one path, never given back
    if (keep)
        buf_retain(b);   //EXPECT COUNT_LEAK
}

// @koichiro file
// REFERENCE COUNTING: a pointer that gave up its share may stay where it is stored when the
// storage itself is deallocated next — nothing can read it again. That holds for the object
// (`free(h)`) and for a table reached through it (`free(a->table)`), and for nothing else: a
// call in between, or the deallocation of some other storage, still finds the stale pointer.
#include <stdlib.h>

// @allocator rc::heap { alloc: malloc calloc, free: free }
// @refcounted Buf { count: refs, retain: buf_retain, release: buf_release }
typedef struct Buf { int refs; int len; } Buf;
typedef struct Arr { Buf **table; Buf **spare; int entries; } Arr;
typedef struct Inline { Buf *slots[4]; } Inline;

void buf_retain(Buf *b) { b->refs++; }
// @frees(b)
void buf_release(Buf *b) { if (--b->refs == 0) free(b); }
void other(void);

// @frees(a)
// @frees(a.table)
void table_freed(Arr *a) {             // ok
    for (int i = 0; i < a->entries; i++)
        buf_release(a->table[i]);
    free(a->table);
    free(a);
}
// @frees(h)
void object_freed(Inline *h) {         // ok
    for (int i = 0; i < 4; i++)
        buf_release(h->slots[i]);
    free(h);
}
// @frees(a.table)
void one_element(Arr *a) {             // one element released: the others may hold shares
    buf_release(a->table[0]);
    free(a->table);   //EXPECT COUNT_LEAK
}
// @frees(a.spare)
void other_table_freed(Arr *a) {       // the released pointers are in `table`, not in `spare`
    for (int i = 0; i < a->entries; i++)
        buf_release(a->table[i]);   //EXPECT COUNT_SLOT_DANGLING
    free(a->spare);   //EXPECT COUNT_SLOT_DANGLING COUNT_LEAK
}
// @frees(a.table)
void call_in_between(Arr *a) {         // `other` may read the table before it is freed
    for (int i = 0; i < a->entries; i++)
        buf_release(a->table[i]);
    other();   //EXPECT COUNT_SLOT_DANGLING
    free(a->table);
}

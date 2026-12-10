// @koichiro file
// REFERENCE COUNTING: an object that holds pointers to counted objects may be destroyed only
// when each of them has given up its share. `delete` of a plain struct asks that of the
// caller, as `free` does; a class with its own destructor gives its members up there, and the
// destructor is checked for it. A release right before the storage is gone leaves nothing
// that could be read again.
#include <stdlib.h>

// @refcounted Buf { count: refs, retain: buf_retain, release: buf_release }
struct Buf { int refs; int len; };
void buf_retain(Buf *b) noexcept { b->refs++; }
// @frees(b)
void buf_release(Buf *b) noexcept { if (--b->refs == 0) delete b; }

struct Plain { Buf *buf; };
struct Arr { Buf **table; int entries; };
struct Base { Buf *buf; };
struct Derived : Base { int n; };

struct Good {                          // ok: the destructor releases the member
    Buf *buf;
    ~Good() { if (buf) buf_release(buf); }
};
struct GoodThis {                      // ok: the same through `this`
    Buf *buf;
    ~GoodThis() { buf_release(this->buf); }
};
struct Bad {                           // the destructor forgets the member
    Buf *buf;
    ~Bad() { }   //EXPECT COUNT_LEAK
};
struct BadOnePath {                    // released on one path only
    Buf *buf;
    bool keep;
    ~BadOnePath() {
        if (keep) return;   //EXPECT COUNT_LEAK
        buf_release(buf);
    }
};
struct Slots {                         // ok: every element is released
    Buf *slots[4];
    ~Slots() {
        for (int i = 0; i < 4; i++)
            buf_release(slots[i]);
    }
};
struct BadSlots {                      // the elements are forgotten
    Buf *slots[4];
    ~BadSlots() { }   //EXPECT COUNT_LEAK
};
struct Wraps {                         // ok: the member's own destructor gives it up
    Good inner;
    ~Wraps() { }
};

// @frees(p)
void drop_plain(Plain *p) noexcept {   // the member is never released
    delete p;   //EXPECT COUNT_LEAK
}
// @frees(p)
void drop_plain_ok(Plain *p) noexcept {   // ok
    buf_release(p->buf);
    delete p;
}
// @frees(d)
void drop_derived(Derived *d) noexcept {  // a member of the base class
    delete d;   //EXPECT COUNT_LEAK
}
// @frees(a.table)
void drop_table(Arr *a) noexcept {     // the elements are never released
    delete[] a->table;   //EXPECT COUNT_LEAK
}
// @frees(a.table)
void drop_table_ok(Arr *a) noexcept {  // ok
    for (int i = 0; i < a->entries; i++)
        buf_release(a->table[i]);
    delete[] a->table;
}
// @frees(g)
void drop_good(Good *g) noexcept {     // ok: the class's destructor does it
    delete g;
}
void scoped_good(Buf *b) noexcept {    // ok: given up when `g` goes out of scope
    Good g;
    buf_retain(b);
    g.buf = b;
}
void scoped_plain(Buf *b) noexcept {   // a plain struct has nothing that gives it up
    Plain p;
    buf_retain(b);
    p.buf = b;
}   //EXPECT COUNT_LEAK

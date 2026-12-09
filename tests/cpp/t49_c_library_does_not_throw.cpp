// A function of the C standard library does not throw: C++ requires it of the memory, string
// and conversion functions. glibc says so on each declaration (`__THROW`); the libraries of
// macOS and Windows declare them with no exception specification, and a call of one is still
// not a way out of the caller. The declarations below are marked as a system header's and
// carry no specification, as those libraries' are. A function of the program with no
// specification may throw, as ever.
# 1 "c_library_without_exception_specifications.h" 1 3
extern "C" {
void *malloc(__SIZE_TYPE__ n);
void free(void *p);
char *strcpy(char *dst, const char *src);
}
# 14 "t49_c_library_does_not_throw.cpp" 2

// @borrows(s)
void show(char *s);                               // of the program, no specification: may throw

// @koichiro
void library_calls_only() {
  /* @mem t::a { free: free, owner: a } */
  char *a = (char *)malloc(8);
  /* @mem t::b { free: free, owner: b } */
  char *b = (char *)malloc(8);                    // not a way out: `a` is not lost here
  if (a && b) strcpy(a, b);
  free(b);
  free(a);
}

// @koichiro
void program_call_between() {
  /* @mem t::c { free: free, owner: c } */
  char *c = (char *)malloc(8);
  show(c);                                        //EXPECT LEAK_ON_THROW
  free(c);
}


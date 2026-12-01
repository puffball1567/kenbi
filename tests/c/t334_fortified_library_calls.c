// @spatial
// A C library may spell its memory and string functions as macros over the compiler's checked
// builtins - the headers of macOS do: `memcpy(d, s, n)` is
// `__builtin___memcpy_chk(d, s, n, __builtin_object_size(d, 0))`. Such a call is read as the
// call the source wrote, with the function's own arguments, so the checks of a size and of the
// buffers it is for are the same as for the plain function. The macros are written out here so
// that the file reads the same with any library.
typedef __SIZE_TYPE__ size_t;

#define memcpy(dest, ...) \
  __builtin___memcpy_chk(dest, __VA_ARGS__, __builtin_object_size(dest, 0))
#define memset(dest, ...) \
  __builtin___memset_chk(dest, __VA_ARGS__, __builtin_object_size(dest, 0))
#define strncpy(dest, ...) \
  __builtin___strncpy_chk(dest, __VA_ARGS__, __builtin_object_size(dest, 1))
#define snprintf(str, len, ...) \
  __builtin___snprintf_chk(str, len, 0, __builtin_object_size(str, 1), __VA_ARGS__)

extern char dstbuf[64];

void copy_unbounded(const char *src, int len) {
  memcpy(dstbuf, src, len);                       //EXPECT UNVALIDATED_SIZE
}

void copy_bounded(const char *src, size_t len) {
  if (len <= 64) {
    memcpy(dstbuf, src, len);                     // bounded on this path
  }
}

void copy_too_much(const char *src) {
  memcpy(dstbuf, src, 65);                        //EXPECT INAPPROPRIATE_BOUND
}

void fill_unbounded(int len) {
  memset(dstbuf, 0, len);                         //EXPECT UNVALIDATED_SIZE
}

void name_unbounded(const char *src, int len) {
  strncpy(dstbuf, src, len);                      //EXPECT UNVALIDATED_SIZE
}

// the size of a formatted write is its second argument, before the two the macro adds
void format_unbounded(const char *s, int len) {
  snprintf(dstbuf, len, "%s", s);                 //EXPECT UNVALIDATED_SIZE
}

void format_bounded(const char *s) {
  snprintf(dstbuf, sizeof dstbuf, "%s", s);
}

void format_too_much(const char *s) {
  snprintf(dstbuf, 65, "%s", s);                  //EXPECT INAPPROPRIATE_BOUND
}

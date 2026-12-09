#include <stdlib.h>
#include "lib.h"

// @koichiro
// @frees(p)
void lib_release(char *p) {
  free(p);
}

// @koichiro
// @owns
char *lib_make(int n) {
  /* @mem lib::buf { free: free, owner: q } */
  char *q = malloc(n);
  return q;
}

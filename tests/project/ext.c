#include <stdlib.h>
#include "ext.h"
#include "lib.h"

/* no `@koichiro` marker above it: the body is here, koichiro did not check it -> `unchecked` */
// @frees(p)
void ext_take(char *p) {
  free(p);
}

/* under `@koichiro`, and the body CONTRADICTS its contract — it never releases p.
   Published as `red`: the contract exists, and relying on it would be a mistake. */
// @koichiro
// @frees(p)
void ext_bad(char *p) {
  (void) p;
}

/* under `@koichiro` and clean, but it discharges the obligation through a boundary no file here
   defines. GREEN — the boundary is declared — with trust residue, so `green`, never
   `verified`. */
// @koichiro
// @frees(p)
void ext_trusting(char *p) {
  vendor_release(p);
}

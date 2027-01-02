#include "u.h"
int main (void) { START (); int r = socket (AF_UNIX, SOCK_STREAM, PF_UNIX), e = errno; printf ("%s: socket (AF_UNIX, SOCK_STREAM, PF_UNIX): %s, expected a descriptor\n", r < 0 ? "BUG" : "ok", err (r < 0 ? e : 0)); }

/* Alternatives and ? in a regex with a back reference.  */
#include "h.h"
int main (void)
{
  START;
  check ("C", "(a|b)c\\1", E, "aca", 2, "0-3 0-1");
  check ("C", "^(['\"]?)foo\\1$", E, "'foo'", 2, "0-5 0-1");
  check ("C", "^(['\"]?)foo\\1$", E, "foo", 2, "0-3 0-0");
  check ("C", "<(b|i)>.*</\\1>", E, "x <b>y</b>", 2, "2-10 3-4");
  check ("C", "\\(.\\)x\\{0,1\\}\\1", 0, "axa", 2, "0-3 0-1");
  check ("C", "^(-*)(foo|bar)\\1$", E, "--foo", 1, "no match");
  check ("C", "(.?)\\1", E, "aa", 2, "0-2 0-1");
}

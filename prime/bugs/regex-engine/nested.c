/* A * in a * and a back reference: backref() calls itself forever.  */
#include "h.h"
int main (void)
{
  START;
  check ("C", "((a)*)*\\2", E, "ba", 1, "no match");
  check ("C", "^(([a-z])* *)*\\2$", E, "ab cd", 1, "no match");
  check ("C", "^(([a-z]+)*,*)*;\\2$", E, "foo,bar;baz", 1, "no match");
  check ("C", "\\(\\(a\\)*\\)*\\2", 0, "ba", 1, "no match");
}

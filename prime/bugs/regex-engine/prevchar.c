/* \>, \b and \B after a multibyte character: walk() looks at its last byte only.
   regexec() crashes, or returns a match behind the end of the string.  */
#include "h.h"
int main (void)
{
  START;
  check (U, "(.+)\\>", E, "café", 2, "0-5 0-5");
  check (U, "\\<(\\w+)\\>", E, "olé olé", 2, "0-4 0-4");
  check (U, "\\(.*\\)\\>", 0, "Übergrößé", 2, "0-13 0-13");
  check_after (U, "\\>[,.]", E, "olé, x", "abc, def", 0, 1, "4-5");
  check_after (U, "\\B[bc]", E, "éb", "abc", 0, 1, "2-3");
}

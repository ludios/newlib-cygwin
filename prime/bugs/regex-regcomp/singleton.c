/* A bracket expression with one ASCII character, or an inverted one, loses its
   non-ASCII characters, or its ^.  */
#include "re.h"
int main (void)
{
  START;
  check (U, "[éa]", E, "é", 0, 2);
  check (U, "[а-я ]+", E, "привет мир", 0, 19);
  check (U, "[^é]", E, "é", -1, -1);
  check (U, "[^é]", E, "x", 0, 1);
  check ("C.UTF-8", "[^\x01-\x7f]", E, "abcé", 3, 5);
}

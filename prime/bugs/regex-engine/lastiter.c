/* The offsets of a group with + or * after it: the last repetition.
   (That (a*)+ ends with an empty one is documented in regex.3.)  */
#include "h.h"
int main (void)
{
  START;
  check ("C", "^(a|ab|bcd)+$", E, "abcd", 2, "0-4 1-4");
  check ("C", "^(in|int|to)+$", E, "into", 2, "0-4 2-4");
  check ("C", "^(a|b|ab|c|bcd)*$", E, "abcd", 2, "0-4 1-4");
  check ("C", "^(re|rea|act)+$", E, "react", 2, "0-5 2-5");
}

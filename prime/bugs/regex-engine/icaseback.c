/* REG_ICASE and back references.  */
#include "h.h"
int main (void)
{
  START;
  check ("C", "(a)\\1", E | I, "aA", 1, "0-2");
  check ("C", "\\<([a-z]+) \\1\\>", E | I, "The the cat", 1, "0-7");
  check (U, "\\(.\\)\\1", I, "éÉ", 1, "0-4");
}

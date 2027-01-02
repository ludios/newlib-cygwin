/* With a single-byte charset, regcomp() stores Unicode values, but regexec()
   compares them with the bytes of the string.  */
#include "re.h"
int main (void)
{
  START;
  check ("ru_RU.KOI8-R", "\xd0\xd2\xc9\xd7\xc5\xd4", E, "\xd0\xd2\xc9\xd7\xc5\xd4", 0, 6);
  check ("ru_RU.CP1251", "[\xe0-\xff]", E, "\xef", 0, 1);
  check ("de_DE.ISO-8859-15", "\xa4", E, "\xa4", 0, 1);
  check ("en_US.CP1252", "\x80", E, "\x80", 0, 1);
  check ("C", "[[:alpha:]]", E, "\xc3\xa9", -1, -1);
}

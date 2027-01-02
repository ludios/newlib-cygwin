/* \b, \< and \> with letters above U+00FF: ISWORD() looks at their low 8 bits.  */
#include "h.h"
int main (void)
{
  START;
  check (U, "\\<мир", E, "мир", 1, "0-6");
  check (U, "\\bмир\\b", E, "миру мир", 1, "9-15");
  check (U, "\\<日本", E, "日本", 1, "0-6");
  check (U, "\\<b", E, "жb", 1, "no match");
  check (U, "(.)\\1\\>", E, "éé", 1, "0-4");
}

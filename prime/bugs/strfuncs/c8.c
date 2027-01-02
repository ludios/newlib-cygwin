/* Shows that mbrtoc8() and c8rtomb() can't be linked, and, with a DLL that
   exports them, that mbrtoc8() is wrong. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <wchar.h>
#include <dlfcn.h>
#include <errno.h>
typedef unsigned char c8;
static size_t (*mbrtoc8_) (c8 *, const char *, size_t, mbstate_t *);
static size_t (*c8rtomb_) (char *, c8, mbstate_t *);
static mbstate_t st;
static c8 c;
#define Z memset (&st, 0, sizeof st)
static int bugs;
static void check (const char *what, long got, int gotc, long want, int wantc)
{
  int bad = got != want || (wantc >= 0 && gotc != wantc);
  bugs += bad;
  printf ("%s: %s = %ld, c = %#x, expected %ld, %#x\n", bad ? "BUG" : "ok", what, got, gotc, want, wantc < 0 ? gotc : wantc);
}
#define C(s, n, want, wantc) ({ c = 0x55; long r_ = mbrtoc8_ (&c, s, n, &st); check ("mbrtoc8 (&c, " #s ", " #n ")", r_, c, want, wantc); })
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "C.UTF-8");
  mbrtoc8_ = dlsym (RTLD_DEFAULT, "mbrtoc8");
  c8rtomb_ = dlsym (RTLD_DEFAULT, "c8rtomb");
  printf ("%s: mbrtoc8 is %sexported\n", mbrtoc8_ ? "ok" : "BUG", mbrtoc8_ ? "" : "not ");
  printf ("%s: c8rtomb is %sexported\n", c8rtomb_ ? "ok" : "BUG", c8rtomb_ ? "" : "not ");
  if (!mbrtoc8_ || !c8rtomb_) return 1;
  Z; C ("\xc3\xa4", 2, 2, 0xc3); C ("x", 1, -3, 0xa4); C ("x", 1, 1, 'x');
  Z; C ("\xe2\x82\xac", 3, 3, 0xe2); C ("x", 1, -3, 0x82); C ("x", 1, -3, 0xac); C ("x", 1, 1, 'x');
  Z; C ("\xf0\x9f\x98\x80", 4, 4, 0xf0); C ("x", 1, -3, 0x9f); C ("x", 1, -3, 0x98); C ("x", 1, -3, 0x80); C ("x", 1, 1, 'x');
  Z; C ("\xe2", 1, -2, 0x55); C ("\x82", 1, -2, 0x55); C ("\xac", 1, 1, 0xe2);
  Z; C ("\xff", 1, -1, 0x55);
  Z; C ("", 1, 0, 0);
  Z; C (NULL, 0, 0, 0x55);
  Z; mbrtoc8_ (NULL, "\xc3\xa4", 2, &st); int i; for (i = 0; i < 1000 && mbrtoc8_ (NULL, "x", 1, &st) == -3; i++); check ("number of -3 with a null pointer", i, 0, 1, 0);
  char b[16]; long r = 0;
  Z; static const c8 t[] = { 0xf0, 0x9f, 0x98, 0x80 }; for (i = 0; i < 4; i++) r = c8rtomb_ (b, t[i], &st);
  check ("c8rtomb of 4 octets", r, 0, 4, 0);
  Z; r = c8rtomb_ (b, 0xe2, &st); r = c8rtomb_ (b, 'a', &st); check ("c8rtomb of an incomplete sequence", r, 0, -1, 0);
  Z; r = c8rtomb_ (NULL, 'a', &st); check ("c8rtomb (NULL)", r, 0, 1, 0);
  return bugs;
}

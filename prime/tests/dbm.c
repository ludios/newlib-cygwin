/* dbm.c: Do databases of <ndbm.h> keep what was stored?

   newlib's dbm comes from the BSDs.  Such a file consists of pages, usually of
   4096 bytes.  Each key belongs to a bucket, which has a page of its own, and
   overflow pages after that one if its records need more room.  A record that
   doesn't fit on a page gets overflow pages for itself.

   glibc has no dbm.  */

#include "test.h"
#ifdef __CYGWIN__
#include <malloc.h>
#include <ndbm.h>
#include <cygwin/fs.h>
#include <sys/ioctl.h>
#include <sys/mman.h>

static DBM *
open_db (int flags)
{
  DBM *db = dbm_open ("test", flags, 0600);
  CHECK (db);
  return db;
}

static DBM *
create_db (void)
{
  return open_db (O_RDWR | O_CREAT | O_TRUNC);
}

static DBM *
reopen (DBM *db)
{
  dbm_close (db);
  return open_db (O_RDWR);
}

static datum
text (const char *s)
{
  return (datum) { (void *) s, strlen (s) };
}

/* Return a number as key.  It's valid until the next call. */
static datum
number (int n)
{
  static char s[12];
  snprintf (s, sizeof s, "%d", n);
  return text (s);
}

/* Return a key, one of those that belong to that bucket if there are 4096.  If
   there are fewer, they share a bucket, too. */
static datum
key_in (unsigned bucket, int number)
{
  char *key = malloc (12);
  CHECK (key);
  for (int i = 0;; i++)
    {
      unsigned hash = 0;
      snprintf (key, 12, "%d", i);
      for (const char *p = key; *p; p++)
	{
	  hash = hash * 33 + *p;
	}
      if (hash % 4096 == bucket && number-- == 0)
	{
	  return text (key);
	}
    }
}

/* Return one of some keys that always share a bucket. */
static datum
neighbor (int number)
{
  static datum keys[10];
  if (!keys[number].dptr)
    {
      keys[number] = key_in (0, number);
    }
  return keys[number];
}

/* The numbers in the header of the file, which are big-endian */
enum { ORDER = 2, BUCKET_SIZE, BUCKET_SHIFT, DIRECTORY_SIZE, LAST_GROUP = 8,
       LAST_FREED, LAST_BUCKET, HIGH_MASK, LOW_MASK, FILL_FACTOR, RECORDS,
       HEADER_PAGES, GROUP_ENDS = 17 };

/* Change the header of a closed database. */
static void
set_header (int field, uint32_t number)
{
  unsigned char bytes[] = { number >> 24, number >> 16, number >> 8, number };
  int fd = open ("test.db", O_WRONLY);
  CHECK (fd >= 0);
  CHECK (pwrite (fd, bytes, 4, field * 4) == 4);
  CHECK (close (fd) == 0);
}

/* Return a value of that size.  Each size has different contents. */
static datum
value (int size)
{
  static char *data;
  CHECK ((data = realloc (data, size + 1)));
  for (int i = 0; i < size; i++)
    {
      data[i] = size + i * 7 + i / 256;
    }
  return (datum) { data, size };
}

static void
store (DBM *db, datum key, int size)
{
  CHECK (dbm_store (db, key, value (size), DBM_REPLACE) == 0);
}

/* Return whether the database has the value (size) for this key. */
static bool
has (DBM *db, datum key, int size)
{
  datum found = dbm_fetch (db, key);
  return found.dptr && found.dsize == size
	 && memcmp (found.dptr, value (size).dptr, size) == 0;
}

static uint32_t
get_header (int field)
{
  unsigned char b[4];
  int fd = open ("test.db", O_RDONLY);
  CHECK (fd >= 0);
  CHECK (pread (fd, b, 4, field * 4) == 4);
  CHECK (close (fd) == 0);
  return (uint32_t) b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3];
}

/* Create an empty database with other pages than dbm_open() does. */
static void
create_with_pages (int size)
{
  int header_pages = size < 512 ? 512 / size : 1;
  unsigned char *bitmap = malloc (size);
  dbm_close (create_db ());
  CHECK (truncate ("test.db", 512) == 0);
  set_header (BUCKET_SIZE, size);
  set_header (BUCKET_SHIFT, ffs (size) - 1);
  set_header (HEADER_PAGES, header_pages);
  /* There are two buckets and this overflow page, which tells that one more is
     free. */
  memset (bitmap, 0xff, size);
  bitmap[0] = 0xfd;
  int fd = open ("test.db", O_WRONLY);
  CHECK (pwrite (fd, bitmap, size, (header_pages + 2) * size) == size);
  CHECK (close (fd) == 0);
}

/* Let a closed and empty database have the byte order that others don't use. */
static void
swap_order (void)
{
  set_header (ORDER, 4321);
  /* The same bitmap of overflow pages as in create_with_pages() */
  set_header (3 * 4096 / 4, 0xfffffffd);
}

/* Overflow pages are numbered in 32 groups of up to 2047, each for tables that
   are twice as large as for the one before.  Let a closed and empty database
   continue with the last group, of which some pages are in use. */
static void
use_last_group (int used)
{
  set_header (LAST_GROUP, 31);
  for (int i = 1; i <= 31; i++)
    {
      set_header (GROUP_ENDS + i, 2 + (i == 31 ? used : 0));
    }
}

/* Return how many keys dbm_nextkey() finds, or 10000 if it doesn't end. */
static int
count_keys (DBM *db)
{
  int count = 0;
  for (datum key = dbm_firstkey (db); key.dptr && count < 10000;
       key = dbm_nextkey (db))
    {
      count++;
    }
  return count;
}

/* Store values of the size 1 for the numbers from 0 to count - 1. */
static void
store_numbers (DBM *db, int count)
{
  for (int i = 0; i < count; i++)
    {
      store (db, number (i), 1);
    }
}

/* Return which number a key is, and check that it is one. */
static int
get_number (datum key)
{
  char s[12] = "";
  CHECK (key.dsize > 0 && key.dsize < (int) sizeof s);
  memcpy (s, key.dptr, key.dsize);
  int n = atoi (s);
  CHECK (number (n).dsize == key.dsize);
  CHECK (memcmp (number (n).dptr, key.dptr, key.dsize) == 0);
  return n;
}

/* Store values of these sizes, up to a 0, in the same bucket. */
static void
store_neighbors (DBM *db, const int *sizes)
{
  for (int i = 0; sizes[i]; i++)
    {
      store (db, neighbor (i), sizes[i]);
    }
}

static void
check_neighbors (DBM *db, const int *sizes)
{
  for (int i = 0; sizes[i]; i++)
    {
      CHECK (has (db, neighbor (i), sizes[i]));
    }
}

/*** Storing records ***/

TEST (insert, 10, "DBM_INSERT doesn't replace a value")
{
  DBM *db = create_db ();
  CHECK (dbm_store (db, text ("key"), value (1), DBM_INSERT) == 0);
  CHECK (dbm_store (db, text ("key"), value (2), DBM_INSERT) == 1);
  CHECK (has (db, text ("key"), 1));
}

TEST (delete, 10, "dbm_delete() deletes only the record with this key")
{
  DBM *db = create_db ();
  store (db, text ("key"), 1);
  store (db, text ("other"), 2);
  CHECK (dbm_delete (db, text ("key")) == 0);
  CHECK (!dbm_fetch (db, text ("key")).dptr);
  CHECK (dbm_delete (db, text ("key")) == -1);
  CHECK (has (db, text ("other"), 2));
}

FIX (replace_longer, 10, "a longer value is still there after dbm_close()")
{
  int sizes[] = { 500, 1700, 1700, 1500, 1500, 2000, 0 };
  DBM *db = create_db ();
  store_neighbors (db, sizes);
  db = reopen (db);
  store (db, neighbor (0), sizes[0] = 1000);
  check_neighbors (db, sizes);
  db = reopen (db);
  check_neighbors (db, sizes);
}

FIX (replace_beside_big, 10, "a longer value doesn't damage a big one")
{
  int sizes[] = { 500, 1700, 1700, 5000, 700, 0 };
  DBM *db = create_db ();
  store_neighbors (db, sizes);
  store (db, neighbor (0), sizes[0] = 1000);
  check_neighbors (db, sizes);
}

FIX (replace_big, 10, "a small value can replace a big one")
{
  DBM *db = create_db ();
  store (db, text ("key"), 6000);
  store (db, text ("key"), 5);
  CHECK (has (db, text ("key"), 5));
  CHECK (dbm_firstkey (db).dsize == 3);
}

FIX (exact_size, 10, "records can fill pages exactly")
{
  /* what a page can hold of a big record */
  int room = 4096 - 7 * sizeof (short);
  int key_sizes[] = { 0, 1, room - 1, room, room + 1, 2 * room };
  char *name = calloc (2, room);
  DBM *db = create_db ();
  for (int i = 0; i < 6; i++)
    {
      datum key = { name, key_sizes[i] };
      for (int size = 0; size < 2 * room; size++)
	{
	  if (size == 0 || (key.dsize + size + 2) % room < 5)
	    {
	      store (db, key, size);
	      CHECK (has (db, key, size));
	      CHECK (dbm_firstkey (db).dsize == key.dsize);
	    }
	}
      CHECK (dbm_delete (db, key) == 0);
      CHECK (!dbm_firstkey (db).dptr);
    }
}

FIX (reuse_last_page, 10, "a big record can use all pages of another one")
{
  /* It needs 2056 overflow pages, but the first group of them has 2047. */
  int size = 8400000;
  DBM *db = create_db ();
  for (int i = 0; i < 2; i++)
    {
      store (db, text ("key"), size);
      CHECK (has (db, text ("key"), size));
      CHECK (dbm_delete (db, text ("key")) == 0);
    }
}

FIX (new_bitmap_page, 5, "a bucket and a big record don't use the same page")
{
  /* After 4 records, there are 3 buckets.  The big one uses 2047 pages of the
     same group, and the last of these becomes a bitmap. */
  create_with_pages (256);
  set_header (FILL_FACTOR, 1);
  DBM *db = open_db (O_RDWR);
  store_numbers (db, 4);
  store (db, text ("big"), 510000);
  store_numbers (db, 40);
  CHECK (has (db, text ("big"), 510000));
  CHECK (count_keys (db) == 41);
}

FIX (last_group, 10, "a file can be larger than 2^31 pages")
{
  uint64_t flags = FS_SPARSE_FL;
  create_with_pages (256);
  use_last_group (0);
  int fd = open ("test.db", O_RDWR);
  CHECK (fd >= 0);
  /* Or Windows wants to have so much space on the disk. */
  CHECK (ioctl (fd, FS_IOC_SETFLAGS, &flags) == 0);
  close (fd);
  DBM *db = open_db (O_RDWR);
  store (db, text ("key"), 1000);
  db = reopen (db);
  CHECK (has (db, text ("key"), 1000));
}

FIX (many_buckets, 10, "there is room for the pointers to more than 65536 buckets")
{
  create_with_pages (256);
  set_header (LAST_BUCKET, 65535);
  set_header (HIGH_MASK, 131071);
  set_header (LOW_MASK, 65535);
  /* This makes the next one add a bucket. */
  set_header (RECORDS, 1 << 24);
  DBM *db = open_db (O_RDWR);
  store (db, text ("key"), 1);
  dbm_close (db);
  CHECK (get_header (LAST_BUCKET) == 65536);
  /* It counts blocks of 256 pointers. */
  CHECK (get_header (DIRECTORY_SIZE) == 512);
}

FIX (full, 10, "if there are no more pages, only the last dbm_store() fails")
{
  dbm_close (create_db ());
  use_last_group (2040);
  DBM *db = open_db (O_RDWR);
  store (db, neighbor (0), 1);
  store (db, neighbor (1), 10000);
  errno = 0;
  CHECK (dbm_store (db, neighbor (2), value (30000), DBM_REPLACE) == -1);
  CHECK (errno == EFBIG);
  store (db, neighbor (3), 10000);
  CHECK (count_keys (db) == 3);
  CHECK (has (db, neighbor (0), 1));
  CHECK (has (db, neighbor (1), 10000));
  CHECK (!dbm_fetch (db, neighbor (2)).dptr);
  CHECK (has (db, neighbor (3), 10000));
}

FIX (store_fetched, 10, "dbm_store() can store what dbm_fetch() returned")
{
  int sizes[] = { 100, 200, 300, 0 };
  DBM *db = create_db ();
  store_neighbors (db, sizes);
  datum found = dbm_fetch (db, neighbor (0));
  found.dsize = 50;
  CHECK (dbm_store (db, neighbor (0), found, DBM_REPLACE) == 0);
  found = dbm_fetch (db, neighbor (0));
  CHECK (found.dsize == 50);
  CHECK (memcmp (found.dptr, value (100).dptr, 50) == 0);
  /* The same with a key */
  store (db, dbm_firstkey (db), 400);
  CHECK (count_keys (db) == 3);
  CHECK (has (db, neighbor (0), 400) + has (db, neighbor (1), 400)
	 + has (db, neighbor (2), 400) == 1);
}

FIX (store_evicted, 10, "the same if the page is no longer in memory")
{
  datum other = key_in (1, 0);
  int sizes[] = { 100000, 0 };
  DBM *db = create_db ();
  store_neighbors (db, sizes);
  store (db, other, 100);
  db = reopen (db);
  datum found = dbm_fetch (db, other);
  /* Looking for this key reads all pages of the big record. */
  CHECK (dbm_store (db, neighbor (1), found, DBM_REPLACE) == 0);
  CHECK (has (db, neighbor (1), 100));
}

/*** Finding records ***/

FIX (key_before_hole, 10, "dbm_fetch() doesn't read beyond the end of a key")
{
  size_t hole = 65536;
  char *memory = mmap (NULL, 2 * hole, PROT_READ | PROT_WRITE,
		       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK (memory != MAP_FAILED);
  CHECK (mprotect (memory + hole, hole, PROT_NONE) == 0);
  DBM *db = create_db ();
  store (db, (datum) { calloc (1, 10000), 10000 }, 1);
  /* Some of these have the same hash as the key in the database. */
  for (int size = 5000; size < 5010; size++)
    {
      CHECK (!dbm_fetch (db, (datum) { memory + hole - size, size }).dptr);
    }
}

FIX (same_number, 10, "a bucket isn't taken for an overflow page")
{
  dbm_close (create_db ());
  set_header (FILL_FACTOR, 1);
  DBM *db = open_db (O_RDWR);
  store (db, neighbor (0), 1);
  /* The number of its first overflow page is 2050, because that's how these are
     counted. */
  store (db, neighbor (1), 9000);
  store_numbers (db, 4200);
  /* Now, there are more than 2050 buckets.  The cache has 16 pages.  Try to
     let bucket 2050 replace the overflow page, but not the one before it. */
  for (int others = 0; others < 16; others++)
    {
      db = reopen (db);
      CHECK (has (db, neighbor (1), 9000));
      CHECK (has (db, neighbor (0), 1));
      for (int i = 0; i < others; i++)
	{
	  dbm_fetch (db, key_in (i + 1, 0));
	}
      dbm_fetch (db, key_in (2050, 0));
      CHECK (has (db, neighbor (1), 9000));
    }
}

/*** Finding all keys ***/

TEST (iterate, 10, "dbm_firstkey() and dbm_nextkey() return each key once")
{
  bool seen[1000] = { false };
  int count = 0;
  DBM *db = create_db ();
  CHECK (!dbm_firstkey (db).dptr);
  store_numbers (db, 1000);
  db = reopen (db);
  for (datum key = dbm_firstkey (db); key.dptr; key = dbm_nextkey (db))
    {
      int n = get_number (key);
      CHECK (n >= 0 && n < 1000 && !seen[n]);
      seen[n] = true;
      count++;
    }
  CHECK (count == 1000);
}

FIX (iterate_and_fetch, 10, "dbm_fetch() doesn't disturb dbm_nextkey()")
{
  bool seen[2000] = { false };
  int count = 0;
  DBM *db = create_db ();
  store_numbers (db, 2000);
  for (datum key = dbm_firstkey (db); key.dptr; key = dbm_nextkey (db))
    {
      int n = get_number (key);
      CHECK (n >= 0 && n < 2000 && !seen[n]);
      seen[n] = true;
      count++;
      CHECK (has (db, number ((n * 7 + 1) % 2000), 1));
    }
  CHECK (count == 2000);
}

FIX (iterate_big, 10, "dbm_nextkey() goes on after a big record")
{
  DBM *db = create_db ();
  store_numbers (db, 100);
  store (db, number (0), 100000);
  db = reopen (db);
  CHECK (count_keys (db) == 100);
}

FIX (iterate_and_delete, 10, "a loop over all keys can delete them")
{
  int count = 0;
  DBM *db = create_db ();
  store_numbers (db, 200);
  store (db, number (100), 5000);
  store (db, number (150), 100000);
  for (datum key = dbm_firstkey (db); key.dptr; key = dbm_nextkey (db))
    {
      int n = get_number (key);
      CHECK (dbm_delete (db, key) == 0);
      count++;
      /* Delete some others, too, before or after the current one. */
      if (n % 3 == 0 && dbm_delete (db, number (n ^ 1)) == 0)
	{
	  count++;
	}
    }
  CHECK (count == 200);
  CHECK (!dbm_firstkey (db).dptr);
}

FIX (iterate_and_replace, 10, "a loop over all keys can replace the values")
{
  int count = 0;
  DBM *db = create_db ();
  store_numbers (db, 200);
  for (datum key = dbm_firstkey (db); key.dptr; key = dbm_nextkey (db))
    {
      datum found = dbm_fetch (db, key);
      CHECK (found.dsize == 1 && *(char *) found.dptr != 'x');
      CHECK (dbm_store (db, key, text ("x"), DBM_REPLACE) == 0);
      count++;
    }
  CHECK (count == 200);
}

/*** Everything together ***/

/* Return a key that begins with this number.  Some are as long as a page. */
static datum
long_key (int n, int page_size)
{
  static char *data;
  datum key = number (n);
  if (n % 8 == 0)
    {
      int size = page_size - 100 + n;
      CHECK ((data = realloc (data, size)));
      memset (data, '-', size);
      memcpy (data, key.dptr, key.dsize);
      key = (datum) { data, size };
    }
  return key;
}

/* Do random operations on a closed and empty database, and compare it with a
   simple model. */
static void
check_random (int page_size)
{
  enum { KEYS = 200 };
  int sizes[KEYS] = { 0 };	/* of the values, or 0 */
  DBM *db = open_db (O_RDWR);
  for (int operation = 1; operation <= 2000; operation++)
    {
      int n = rand () % KEYS;
      int size = 1 + rand () % (rand () % 8 ? 100 : 5 * page_size);
      datum key = long_key (n, page_size);
      switch (rand () % 4)
	{
	case 0:
	  CHECK (dbm_delete (db, key) == (sizes[n] ? 0 : -1));
	  sizes[n] = 0;
	  break;
	case 1:
	  CHECK (dbm_store (db, key, value (size), DBM_INSERT)
		 == (sizes[n] ? 1 : 0));
	  sizes[n] = sizes[n] ? sizes[n] : size;
	  break;
	case 2:
	  store (db, key, size);
	  sizes[n] = size;
	  break;
	case 3:
	  CHECK (sizes[n] ? has (db, key, sizes[n])
			  : !dbm_fetch (db, key).dptr);
	  break;
	}
      if (operation % 500)
	{
	  continue;
	}

      /* Find all keys, and delete other ones meanwhile. */
      bool seen[KEYS] = { false };
      db = reopen (db);
      for (key = dbm_firstkey (db); key.dptr; key = dbm_nextkey (db))
	{
	  char start[5] = "";
	  memcpy (start, key.dptr, key.dsize < 4 ? key.dsize : 4);
	  n = atoi (start);
	  CHECK (n >= 0 && n < KEYS && sizes[n] && !seen[n]);
	  CHECK (key.dsize == long_key (n, page_size).dsize);
	  CHECK (memcmp (key.dptr, long_key (n, page_size).dptr, key.dsize)
		 == 0);
	  CHECK (has (db, key, sizes[n]));
	  seen[n] = true;
	  n = rand () % KEYS;
	  if (n % 4 == 0)
	    {
	      dbm_delete (db, long_key (n, page_size));
	      sizes[n] = 0;
	    }
	}
      for (n = 0; n < KEYS; n++)
	{
	  CHECK (seen[n] || !sizes[n]);
	}
    }
}

FIX (random, 10, "random operations do what they should")
{
  dbm_close (create_db ());
  check_random (4096);
}

FIX (random_small_pages, 10, "the same with pages of 256 bytes")
{
  create_with_pages (256);
  check_random (256);
}

FIX (random_large_pages, 10, "the same with pages of 32768 bytes")
{
  create_with_pages (32768);
  check_random (32768);
}

FIX (random_swapped, 10, "the same with the other byte order")
{
  dbm_close (create_db ());
  swap_order ();
  check_random (4096);
}

/*** Errors ***/

FIX (read_error, 10, "dbm_error() tells that reading failed")
{
  DBM *db = create_db ();
  store (db, text ("key"), 1);
  db = reopen (db);
  CHECK (!dbm_error (db));
  CHECK (close (dbm_dirfno (db)) == 0);
  CHECK (!dbm_fetch (db, text ("key")).dptr);
  CHECK (dbm_error (db));
  dbm_clearerr (db);
  CHECK (dbm_store (db, text ("key"), value (2), DBM_REPLACE) == -1);
  CHECK (dbm_error (db));
  dbm_clearerr (db);
  CHECK (!dbm_firstkey (db).dptr);
  CHECK (dbm_error (db));
}

/* Replace the descriptor of a database, so that reading or writing fails. */
static void
set_descriptor (DBM *db, int flags)
{
  int fd = open ("test.db", flags);
  CHECK (fd >= 0);
  CHECK (dup2 (fd, dbm_dirfno (db)) >= 0);
  CHECK (close (fd) == 0);
}

/* Check that a database keeps all records if its descriptor has the wrong flags
   for a while. */
static void
check_errors (DBM *db, int flags)
{
  int changed = 10, failed = 10;
  for (int i = 0; i < 100; i++)
    {
      store (db, number (i), 1000);
    }
  db = reopen (db);
  for (int i = 0; i < 10; i++)
    {
      store (db, number (i), 999);
    }
  set_descriptor (db, flags);
  while (flags == O_WRONLY ? dbm_fetch (db, number (failed)).dptr != NULL
	 : dbm_store (db, number (failed), value (999), DBM_REPLACE) == 0)
    {
      failed++;
    }
  CHECK (failed < 100);
  if (flags == O_RDONLY)
    {
      changed = failed;
      for (int i = 0; i < 100; i++)
	{
	  CHECK (has (db, number (i), i < changed ? 999 : 1000));
	}
      CHECK (count_keys (db) == 100);
    }
  set_descriptor (db, O_RDWR);
  store (db, number (failed), 999);
  for (int i = 99; i >= 0; i--)
    {
      CHECK (dbm_fetch (db, number (i)).dptr);
      CHECK (has (db, number (0), 999));
      CHECK (has (db, number (failed), 999));
    }
  db = reopen (db);
  for (int i = 0; i < 100; i++)
    {
      CHECK (has (db, number (i), i < changed || i == failed ? 999 : 1000));
    }
}

FIX (failed_reads, 10, "if reading fails for a while, no record gets lost")
{
  check_errors (create_db (), O_WRONLY);
}

FIX (failed_writes, 10, "if writing fails for a while, no record gets lost")
{
  check_errors (create_db (), O_RDONLY);
}

FIX (failed_swapped_writes, 10, "the same with the other byte order")
{
  dbm_close (create_db ());
  swap_order ();
  check_errors (open_db (O_RDWR), O_RDONLY);
}

FIX (failed_growth, 10, "if the table can't grow, no record gets lost")
{
  int count = 100;
  DBM *db = create_db ();
  store_numbers (db, count);
  db = reopen (db);
  /* This reads all pages, but not the one that is missing yet. */
  CHECK (count_keys (db) == count);
  set_descriptor (db, O_WRONLY);
  while (dbm_store (db, number (count), value (1), DBM_REPLACE) == 0)
    {
      count++;
      CHECK (count < 200);
    }
  set_descriptor (db, O_RDWR);
  for (int i = 0; i < count; i++)
    {
      CHECK (has (db, number (i), 1));
    }
}

FIX (unreadable_bitmap, 10, "after an error, dbm_close() frees only its memory")
{
  static volatile char *blocks[100];
  DBM *db = create_db ();
  store (db, text ("key"), 1);
  dbm_close (db);
  /* The bitmap of overflow pages is the fourth page. */
  CHECK (truncate ("test.db", 3 * 4096) == 0);
  db = open_db (O_RDWR);
  CHECK (dbm_store (db, text ("big"), value (6000), DBM_REPLACE) == -1);
  dbm_close (db);
  CHECK (truncate ("test.db", 3 * 4096 + 100) == 0);
  db = open_db (O_RDWR);
  CHECK (dbm_store (db, text ("big"), value (6000), DBM_REPLACE) == -1);
  volatile char *block = malloc (4096);
  block[2000] = 'x';
  dbm_close (db);
  for (int i = 0; i < 100; i++)
    {
      blocks[i] = malloc (4096);
      blocks[i][2000] = 0;
    }
  CHECK (block[2000] == 'x');
}

FIX (skip_unreadable, 10, "dbm_error() tells that a big record is unreadable")
{
  int sizes[] = { 10000, 100, 0 };
  DBM *db = create_db ();
  store_neighbors (db, sizes);
  db = reopen (db);
  /* This only reads the beginning of the big record. */
  CHECK (dbm_store (db, neighbor (0), value (1), DBM_INSERT) == 1);
  set_descriptor (db, O_WRONLY);
  CHECK (!dbm_fetch (db, neighbor (1)).dptr);
  CHECK (dbm_error (db));
}

FIX (missing_page, 10, "dbm_fetch() fails if a page of a big record is missing")
{
  static char zeros[4096];
  DBM *db = create_db ();
  store (db, text ("big"), 10000);
  dbm_close (db);
  int fd = open ("test.db", O_WRONLY);
  /* This record is on the fifth page and the next two. */
  CHECK (pwrite (fd, zeros, 4096, 5 * 4096) == 4096);
  db = open_db (O_RDWR);
  CHECK (!dbm_fetch (db, text ("big")).dptr);
  CHECK (dbm_error (db));
  CHECK (!dbm_firstkey (db).dptr);
  CHECK (dbm_delete (db, text ("big")) == -1);
}

FIX (failed_delete, 10, "if dbm_delete() fails, the record is still there")
{
  datum big = { calloc (1, 5000), 5000 }, other = key_in (1, 0);
  DBM *db = create_db ();
  store (db, big, 10000);
  store (db, other, 10000);
  db = reopen (db);
  /* This reads the bitmap of overflow pages. */
  CHECK (dbm_delete (db, other) == 0);
  /* This only reads the pages of the key, not the last ones. */
  CHECK (dbm_store (db, big, value (1), DBM_INSERT) == 1);
  set_descriptor (db, O_WRONLY);
  CHECK (dbm_delete (db, big) == -1);
  set_descriptor (db, O_RDWR);
  store (db, other, 30000);
  db = reopen (db);
  CHECK (has (db, big, 10000));
}

FIX (failed_store, 10, "a dbm_store() that fails doesn't use up any pages")
{
  struct stat st;
  DBM *db = create_db ();
  for (int i = 0; i < 100; i++)
    {
      store (db, number (i), 1000);
    }
  set_descriptor (db, O_RDONLY);
  for (int i = 0; i < 1000; i++)
    {
      CHECK (dbm_store (db, text ("big"), value (100000), DBM_REPLACE) == -1);
    }
  set_descriptor (db, O_RDWR);
  store (db, text ("big"), 100000);
  dbm_close (db);
  CHECK (stat ("test.db", &st) == 0 && st.st_size < 1000000);
}

FIX (cache_size, 10, "after an error, the cache doesn't grow forever")
{
  datum big = { calloc (1, 1), 1 };
  DBM *db = create_db ();
  store (db, big, 10000);
  for (int i = 0; i < 300; i++)
    {
      store (db, number (i), 1000);
    }
  db = reopen (db);
  /* This only reads the beginning of the big record. */
  CHECK (dbm_store (db, big, value (1), DBM_INSERT) == 1);
  set_descriptor (db, O_WRONLY);
  CHECK (!dbm_fetch (db, big).dptr);
  set_descriptor (db, O_RDWR);
  size_t before = mallinfo ().uordblks;
  for (int i = 0; i < 300; i++)
    {
      CHECK (has (db, number (i), 1000));
    }
  CHECK (mallinfo ().uordblks - before < 100000);
}

/*** Opening and closing ***/

TEST (format, 10, "a new file has the known format")
{
  uint16_t page[2048];
  DBM *db = create_db ();
  store (db, text ("a"), 2);
  dbm_close (db);
  CHECK (get_header (0) == 0x061561);
  CHECK (get_header (1) == 2);
  CHECK (get_header (ORDER) == 1234);
  CHECK (get_header (BUCKET_SIZE) == 4096);
  CHECK (get_header (RECORDS) == 1);
  /* The key belongs to the second of two buckets. */
  int fd = open ("test.db", O_RDONLY);
  CHECK (pread (fd, page, 4096, 2 * 4096) == 4096);
  CHECK (page[0] == 2);
  CHECK (page[1] == 4096 - 1);
  CHECK (page[2] == 4096 - 1 - 2);
  CHECK (page[3] == 4096 - 1 - 2 - 5 * 2);
  CHECK (page[4] == 4096 - 1 - 2);
  CHECK (((char *) page)[4095] == 'a');
  CHECK (memcmp ((char *) page + 4093, value (2).dptr, 2) == 0);
}

TEST (read_only, 10, "a database that is opened with O_RDONLY can't change")
{
  DBM *db = create_db ();
  store (db, text ("key"), 1);
  dbm_close (db);
  db = open_db (O_RDONLY);
  CHECK (has (db, text ("key"), 1));
  CHECK (dbm_store (db, text ("key"), value (2), DBM_REPLACE) == -1);
  CHECK (errno == EPERM);
  CHECK (dbm_delete (db, text ("key")) == -1);
  CHECK (has (db, text ("key"), 1));
}

TEST (missing_file, 10, "dbm_open() only creates files with O_CREAT")
{
  CHECK (!dbm_open ("test", O_RDWR, 0));
  CHECK (errno == ENOENT);
  open_db (O_RDWR | O_CREAT);
}

FIX (write_only, 10, "dbm_open() accepts O_WRONLY")
{
  DBM *db = open_db (O_WRONLY | O_CREAT);
  store (db, text ("key"), 1);
  dbm_close (db);
  db = open_db (O_WRONLY);
  store (db, text ("other"), 2);
  db = reopen (db);
  CHECK (has (db, text ("key"), 1));
  CHECK (has (db, text ("other"), 2));
}

FIX (create_errno, 10, "creating a database doesn't set errno to 0")
{
  /* Cygwin sets it to 0 for a relative path. */
  char path[PATH_MAX + 5];
  CHECK (getcwd (path, PATH_MAX));
  strcat (path, "/test");
  errno = EINTR;
  CHECK (dbm_open (path, O_RDWR | O_CREAT, 0600));
  CHECK (errno != 0);
}

FIX (text_mode, 10, "a program that opens files as text can use databases")
{
  extern int _fmode;
  _fmode = O_TEXT;
  DBM *db = create_db ();
  store (db, text ("key"), 1000);
  db = reopen (db);
  CHECK (has (db, text ("key"), 1000));
}

FIX (damaged_header, 10, "dbm_open() rejects files with a damaged header")
{
  static const struct { int field; uint32_t number; } damages[] = {
    { BUCKET_SIZE, 0 }, { BUCKET_SIZE, 4095 }, { BUCKET_SIZE, 65536 },
    { DIRECTORY_SIZE, 0 }, { LAST_GROUP, 32 }, { LAST_GROUP, -1 },
    { LAST_BUCKET, -1 }, { LAST_BUCKET, 0 }, { LAST_BUCKET, 1 << 20 },
    { HIGH_MASK, 1 }, { HIGH_MASK, 2 }, { LOW_MASK, 2 }, { LOW_MASK, -1 },
    { GROUP_ENDS + 1, 1 << 30 }, { GROUP_ENDS + 1, -1 },
    { GROUP_ENDS, 3 }, { GROUP_ENDS, -1 }, { LAST_FREED, 3 },
    { LAST_FREED, -1 }, { ORDER, 0 }
  };
  for (size_t i = 0; i < sizeof damages / sizeof *damages; i++)
    {
      dbm_close (create_db ());
      set_header (damages[i].field, damages[i].number);
      CHECK (!dbm_open ("test", O_RDWR, 0));
      CHECK (errno == EFTYPE);
    }
}

FIX (leaks, 10, "dbm_close() frees everything")
{
  DBM *db = create_db ();
  store (db, text ("key"), 50000);
  dbm_close (db);
  size_t before = mallinfo ().uordblks;
  for (int i = 0; i < 20; i++)
    {
      db = open_db (O_RDWR);
      CHECK (has (db, dbm_firstkey (db), 50000));
      dbm_close (db);
    }
  CHECK (mallinfo ().uordblks - before < 50000);
}

FIX (failed_close, 10, "dbm_close() frees everything, even if writing fails")
{
  DBM *db = create_db ();
  store (db, text ("key"), 10000);
  dbm_close (db);
  size_t before = mallinfo ().uordblks;
  for (int i = 0; i < 20; i++)
    {
      db = open_db (O_RDWR);
      store (db, text ("key"), 10000 - i);
      set_descriptor (db, O_RDONLY);
      dbm_close (db);
    }
  CHECK (mallinfo ().uordblks - before < 50000);
}

#endif

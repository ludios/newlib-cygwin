# Compile the tests.  ./build-dll and ./test-dll do this in the container:
#
#	make -C prime/tests cygwin CYGWIN=DIRECTORY
#	make -C prime/tests linux LINUX=DIRECTORY
#	make -C prime/tests winsup WINSUP=DIRECTORY BUILD=DIRECTORY
#
# "winsup" is Cygwin's own test suite, in winsup/testsuite.  Its own Makefile
# needs all of Cygwin's utilities, and Windows.  BUILD is where Cygwin was built,
# because the installed libcygwin.a doesn't have its newest functions.

CC = x86_64-pc-cygwin-gcc
CFLAGS = -std=gnu17 -O2 -Wall -Wextra
PROGRAMS = $(basename $(wildcard *.c))
HEADERS = $(wildcard *.h)

SUITE = ../../winsup/testsuite
SUITE_CFLAGS = -std=gnu17 -O1 -w -I$(CURDIR)/$(SUITE)/libltp/include \
	       -isystem $(CURDIR)/../../winsup/cygwin/include \
	       -isystem $(CURDIR)/../../newlib/libc/include
SUITE_LIBRARY = $(wildcard $(SUITE)/libltp/lib/*.c)
# ulimit01 doesn't compile, and win32 and winchild need a Windows compiler.
SUITE_PROGRAMS = $(filter-out %/ulimit01 %/win32 %/winchild,\
		   $(patsubst $(SUITE)/winsup.api/%.c,%,\
		     $(shell find $(SUITE)/winsup.api -name '*.c')))

cygwin: $(PROGRAMS:%=$(CYGWIN)/%.exe)
linux: $(PROGRAMS:%=$(LINUX)/%)
winsup: $(SUITE_PROGRAMS:%=$(WINSUP)/%.exe)

$(CYGWIN)/%.exe: %.c $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $< -lntdll -lwinmm

$(LINUX)/%: %.c $(HEADERS)
	gcc $(CFLAGS) -o $@ $<

$(WINSUP)/%.exe: $(SUITE)/winsup.api/%.c $(WINSUP)/libltp.a
	@mkdir -p $(@D)
	$(CC) $(SUITE_CFLAGS) -o $@ $< $(WINSUP)/libltp.a \
	  -L$(BUILD)/x86_64-pc-cygwin/winsup/cygwin -lntdll -lwinmm

$(WINSUP)/libltp.a: $(SUITE_LIBRARY)
	mkdir -p $(@D)/libltp
	cd $(@D)/libltp && $(CC) $(SUITE_CFLAGS) -c $(SUITE_LIBRARY:%=$(CURDIR)/%)
	x86_64-pc-cygwin-ar rcs $@ $(@D)/libltp/*.o

.PHONY: cygwin linux winsup

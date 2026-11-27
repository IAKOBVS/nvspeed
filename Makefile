NVMLLIB = /opt/cuda/lib64
NVMLLDFLAGS += -lnvidia-ml
CFLAGS += -L$(NVMLLIB) $(NVMLLDFLAGS)

CFLAGS += -g -O2 -flto -march=native -fanalyzer -Wno-unknown-argument -Wpedantic -pedantic -Wall -Wextra -Wuninitialized -Wshadow -Warray-bounds -Wnull-dereference -Wformat -Wunused -Wwrite-strings
PROG = nvspeed
PREFIX = /usr/local

all: $(PROG) nvspeed-print

nvspeed-print: nvspeed-print.c $(REQ) $(PROG)
	$(CC) -o $@ nvspeed-print.c $(CFLAGS) $(CPPFLAGS) $(LDFLAGS)

nvspeed: config.h macros.h $(PROG).c
	$(CC) -o $@ $(PROG).c $(CFLAGS) $(CPPFLAGS) $(LDFLAGS)

config.h:
	cp config.def.h $@

config: config.h

test: config.h macros.h tests/test.h tests/fake_nvml.h tests/tests.c tests/test_print.c tests/test_notemp.c
	$(CC) -I. -o test tests/tests.c $(CFLAGS) $(CPPFLAGS) $(LDFLAGS)
	$(CC) -I. -o test_print tests/test_print.c $(CFLAGS) -Wno-analyzer-fd-leak $(CPPFLAGS) $(LDFLAGS)
	$(CC) -I. -o test_notemp tests/test_notemp.c $(CFLAGS) -Wno-unused-function -Wno-unused-variable $(CPPFLAGS) $(LDFLAGS)
	./test
	./test_print
	./test_notemp

clean:
	rm -f $(PROG) nvspeed-print test test_print test_notemp

install: $(PROG) nvspeed-print
	chmod 755 $^
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	command -v rsync >/dev/null && rsync -a -r -c $^ $(DESTDIR)$(PREFIX)/bin || cp -f $^ $(DESTDIR)$(PREFIX)/bin

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(PROG) $(DESTDIR)$(PREFIX)/bin/nvspeed-print

CC = m68k-xelf-gcc
PYTHON = python3
ROOT ?= /e/X68_DEV
VERSION = 9.3
UPSTREAM = $(ROOT)/sources/nano/nano-$(VERSION)
CFLAGS = -m68000 -O2 -g -Wall -Wextra
CPPFLAGS = -DHAVE_CONFIG_H -I. -Iport -Ibuild/src -Ibuild
LDFLAGS = -Wl,-Map,nano.map
SOURCES = browser chars color cut files global help history move nano prompt rcfile search text utils winio
POSIX_SOURCES = regcomp regexec regerror regfree glob
POSIX_DIR = $(ROOT)/sources/newlib-nano-posix
RUN68 = $(CURDIR)/tools/run68.exe
OBJECTS = $(addprefix build/,$(addsuffix .o,$(SOURCES))) build/curses.o build/text_vram.o build/compat.o build/i18n.o build/syntax_fast.o build/lockname.o $(addprefix build/posix-,$(addsuffix .o,$(POSIX_SOURCES)))
.DEFAULT_GOAL := all
.SECONDARY:
.PHONY: all run deploy clean test test-console test-display test-i18n test-syntax test-syntax-fast test-syntax-edits test-vram test-regex test-backspace test-history test-locking
all: nano.x
build/builtin_syntax.h: tools/build_builtin_syntax.py $(UPSTREAM)/syntax/c.nanorc
	$(PYTHON) tools/build_builtin_syntax.py "$(UPSTREAM)/syntax/c.nanorc" $@
build/.prepared: tools/prepare.py config.h compat.h port/syntax_fast.h port/lockname.h build/builtin_syntax.h $(UPSTREAM)/src/nano.c
	$(PYTHON) tools/prepare.py "$(UPSTREAM)" build/src
	@touch $@
build/src/%.c: | build/.prepared
	@test -f $@
$(OBJECTS): Makefile
build/%.o: build/src/%.c build/.prepared port/curses.h port/libintl.h config.h compat.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/curses.o: port/curses.c port/curses.h port/text_vram.h port/libintl.h compat.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/chars.o build/curses.o: port/cp932.h
build/utils.o: port/ascii_span.h
build/text_vram.o: port/text_vram.c port/text_vram.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/compat.o: port/compat.c compat.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/lockname.o: port/lockname.c port/lockname.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/syntax_fast_table.h: tools/build_syntax_fast.py build/builtin_syntax.h
	$(PYTHON) tools/build_syntax_fast.py build/c.nrc $@
build/syntax_fast.o: port/syntax_fast.c port/syntax_fast.h build/syntax_fast_table.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/ja_messages.h: tools/build_catalog.py $(UPSTREAM)/po/ja.po
	$(PYTHON) tools/build_catalog.py "$(UPSTREAM)/po/ja.po" $@
build/i18n.o: port/i18n.c port/libintl.h build/ja_messages.h
	$(CC) $(CPPFLAGS) -Ibuild $(CFLAGS) -c $< -o $@
build/posix/.prepared: tools/prepare_regex.py $(wildcard $(POSIX_DIR)/*.[ch])
	$(PYTHON) tools/prepare_regex.py "$(POSIX_DIR)" build/posix
	@touch $@
build/posix/%.c: | build/posix/.prepared
	@test -f $@
build/posix-%.o: build/posix/%.c build/posix/.prepared build/.prepared Makefile
	$(CC) -DNDEBUG -D_GNU_SOURCE -D_POSIX2_RE_DUP_MAX=255 -Dlstat=stat $(CFLAGS) -Ibuild/posix -c $< -o $@
nano.x: $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJECTS)
run: nano.x tools/run68.exe
	$(RUN68) '.\nano.x' $(ARGS)
tools/run68.exe: tools/build_run68.py
	PATH=/mingw64/bin:/usr/bin $(PYTHON) tools/build_run68.py "$(ROOT)/sources/run68x-nano"
deploy: nano.x
	cp nano.x "$(ROOT)/shared/nano.x"
	@mkdir -p "$(ROOT)/shared/ETC"
	@if test ! -e "$(ROOT)/shared/ETC/NANORC"; then cp nanorc "$(ROOT)/shared/ETC/NANORC"; fi
test: nano.x tools/run68.exe test-cmpa test-columns test-console test-display test-i18n test-vram test-regex test-syntax-fast test-syntax-edits test-backspace test-history test-locking
	$(PYTHON) tests/test_port.py
	$(PYTHON) tests/test_port.py --japanese
	$(PYTHON) tests/test_syntax.py
test-syntax: nano.x tools/run68.exe
	$(PYTHON) tests/test_syntax.py
.PHONY: test-cmpa test-columns
test-columns: build/.prepared tools/run68.exe
	@mkdir -p test-results
	$(CC) $(CPPFLAGS) $(CFLAGS) -ffunction-sections -fdata-sections -Wl,--gc-sections tests/charcheck.c build/src/chars.c build/src/utils.c -o test-results/charcheck.x
	$(RUN68) test-results/charcheck.x
test-cmpa: tools/run68.exe
	@mkdir -p test-results
	$(CC) $(CFLAGS) tests/test_cmpa.c -o test-results/cmpa.x
	$(RUN68) test-results/cmpa.x
test-syntax-fast: nano.x tools/run68.exe
	$(PYTHON) tests/test_syntax_fast.py
test-results/syntax-reference.o: port/syntax_fast.c port/syntax_fast.h build/syntax_fast_table.h
	@mkdir -p test-results
	$(CC) $(CPPFLAGS) $(CFLAGS) -DX68_SYNTAX_REFERENCE -c $< -o $@
test-results/nano-reference.x: $(OBJECTS) test-results/syntax-reference.o
	$(CC) $(CFLAGS) -o $@ $(filter-out build/syntax_fast.o,$(OBJECTS)) test-results/syntax-reference.o
test-syntax-edits: nano.x tools/run68.exe test-results/nano-reference.x
	$(PYTHON) tests/test_syntax_edits.py "$(CURDIR)/test-results/nano-reference.x"
test-backspace: nano.x tools/run68.exe
	$(PYTHON) tests/test_backspace.py
test-history: nano.x tools/run68.exe
	$(PYTHON) tests/test_history.py
test-locking: nano.x tools/run68.exe
	@mkdir -p test-results
	PATH=/mingw64/bin:/usr/bin gcc -O2 -Wall -Wextra -Iport tests/test_lock_names.c port/lockname.c -o test-results/locknames.exe
	@test-results/locknames.exe
	$(PYTHON) tests/test_locking.py
test-console: build/ja_messages.h
	@mkdir -p test-results
	PATH=/mingw64/bin:/usr/bin gcc -O2 -Wall -Wextra -Itests/include -Iport -Ibuild tests/test_console.c port/curses.c port/text_vram.c port/i18n.c -o test-results/consolecheck.exe
	@env -u NANO_KEYFILE test-results/consolecheck.exe > test-results/consolecheck.log
	@tail -n 1 test-results/consolecheck.log
test-display: build/ja_messages.h
	@mkdir -p test-results
	PATH=/mingw64/bin:/usr/bin gcc -O2 -Wall -Wextra -Itests/include -Iport -Ibuild tests/test_display.c port/curses.c port/text_vram.c port/i18n.c -o test-results/displaycheck.exe
	@env -u NANO_KEYFILE test-results/displaycheck.exe > test-results/displaycheck.log
	@tail -n 1 test-results/displaycheck.log
test-i18n: build/ja_messages.h
	@mkdir -p test-results
	PATH=/mingw64/bin:/usr/bin gcc -O2 -Wall -Wextra -Iport -Ibuild tests/test_i18n.c port/i18n.c -o test-results/i18ncheck.exe
	@test-results/i18ncheck.exe
test-vram: build/ja_messages.h
	@mkdir -p test-results
	PATH=/mingw64/bin:/usr/bin gcc -DX68_TEXT_TEST -O2 -Wall -Wextra -Itests/include -Iport -Ibuild tests/test_vram.c port/text_vram.c port/curses.c port/i18n.c -o test-results/vramcheck.exe
	@env -u NANO_KEYFILE test-results/vramcheck.exe > test-results/vramcheck.log
	@tail -n 1 test-results/vramcheck.log
test-regex: build/posix/.prepared tools/run68.exe
	$(PYTHON) tests/test_regex.py "$(POSIX_DIR)"
clean:
	rm -rf build
	rm -f nano.x nano.x.elf nano.map

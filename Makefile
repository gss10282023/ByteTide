CC ?= gcc
CSTD ?= c2x
CPPFLAGS ?= -Iinclude
WARN ?= -Wall
THREADFLAGS ?= -pthread

MODE ?= debug

BASE_CFLAGS := $(WARN) -std=$(CSTD) $(THREADFLAGS)
BASE_LDFLAGS := -lm $(THREADFLAGS)

CFLAGS_MODE :=
LDFLAGS_MODE :=

ifeq ($(MODE),debug)
  CFLAGS_MODE += -O0 -g
endif
ifeq ($(MODE),release)
  CFLAGS_MODE += -O2 -DNDEBUG
endif
ifeq ($(MODE),asan)
  CFLAGS_MODE += -O1 -g -fsanitize=address -fno-omit-frame-pointer
  LDFLAGS_MODE += -fsanitize=address
endif
ifeq ($(MODE),ubsan)
  CFLAGS_MODE += -O1 -g -fsanitize=undefined -fno-omit-frame-pointer
  LDFLAGS_MODE += -fsanitize=undefined
endif

CFLAGS := $(BASE_CFLAGS) $(CFLAGS_MODE)
LDFLAGS := $(BASE_LDFLAGS) $(LDFLAGS_MODE)

BUILD_MODE_STAMP := .tmp/build_mode.stamp

.PHONY: FORCE
FORCE:

$(BUILD_MODE_STAMP): FORCE
	@mkdir -p $(dir $@)
	@if [ ! -f $@ ] || [ "$$(cat $@)" != "$(MODE)" ]; then \
		echo "$(MODE)" > $@; \
	fi

.PHONY: all debug release asan ubsan clean test test-unit test-asan test-ubsan test-integration test-integration-optional demo-rarest p1tests p2tests

UNAME_S := $(shell uname -s)
HAVE_EPOLL := 0
ifeq ($(UNAME_S),Linux)
  HAVE_EPOLL := 1
endif

COMMON_SRCS := \
	src/struct/bpkg.c \
	src/struct/hashs.c \
	src/struct/chunks.c \
	src/io/slow_load.c \
	src/io/binary_read.c \
	src/crypt/sha256.c \
	src/preprocess/preprocess.c \
	src/utils/preprocess_utils.c \
	src/utils/pkgchk_utils.c \
	src/utils/tree_utils.c \
	src/tree/fast_construction.c \
	src/tree/slow_construction.c \
	src/phread/phread_pool.c

PKGMAIN_SRCS := \
	src/pkgmain.c \
	src/chk/pkgchk.c \
	$(COMMON_SRCS)

BTIDE_SRCS := \
	src/btide.c \
	src/btide_command/btide_command.c \
	src/config.c \
	src/utils/btide_command_utils.c \
	src/struct/bpkg_list.c \
	src/struct/peer.c \
	src/network/epoll.c \
	src/network/server.c \
	src/network/package.c \
	$(COMMON_SRCS)

PKGMAKE_SRCS := \
	src/pkgmake.c \
	src/crypt/sha256.c

BTIDECTL_SRCS := \
	src/btidectl.c \
	src/net/codec.c \
	$(COMMON_SRCS)

BTIDED_SRCS := \
	src/btided.c \
	src/net/codec.c \
	$(COMMON_SRCS)

ALL_BINS := pkgmain pkgmake btidectl
ifeq ($(HAVE_EPOLL),1)
  ALL_BINS += btide btided
endif

all: $(ALL_BINS)

debug:
	$(MAKE) MODE=debug all

release:
	$(MAKE) MODE=release all

asan:
	$(MAKE) MODE=asan all

ubsan:
	$(MAKE) MODE=ubsan all

pkgmain: $(BUILD_MODE_STAMP) $(PKGMAIN_SRCS)
	$(CC) $(filter-out $(BUILD_MODE_STAMP),$^) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@

pkgchecker: pkgmain

pkgmake: $(BUILD_MODE_STAMP) $(PKGMAKE_SRCS)
	$(CC) $(filter-out $(BUILD_MODE_STAMP),$^) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@

ifeq ($(HAVE_EPOLL),1)
btide: $(BUILD_MODE_STAMP) $(BTIDE_SRCS)
	$(CC) $(filter-out $(BUILD_MODE_STAMP),$^) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@
else
btide:
	@echo "btide requires Linux epoll; run it via Docker (see ./scripts/demo.sh)."
	@exit 1
endif

ifeq ($(HAVE_EPOLL),1)
btided: $(BUILD_MODE_STAMP) $(BTIDED_SRCS)
	$(CC) $(filter-out $(BUILD_MODE_STAMP),$^) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@
else
btided:
	@echo "btided requires Linux epoll; run it via Docker (see ./scripts/demo.sh)."
	@exit 1
endif

btidectl: $(BUILD_MODE_STAMP) $(BTIDECTL_SRCS)
	$(CC) $(filter-out $(BUILD_MODE_STAMP),$^) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@

# Required for Part 1 compatibility: make sure it outputs a .o file.
pkgchk.o: $(BUILD_MODE_STAMP) src/chk/pkgchk.c
	$(CC) -c src/chk/pkgchk.c $(CPPFLAGS) $(CFLAGS) -o $@

test: test-unit test-integration-optional

test-unit:
	$(MAKE) tests/unit/test_codec
	./tests/unit/test_codec

test-asan:
	$(MAKE) MODE=asan test-unit

test-ubsan:
	$(MAKE) MODE=ubsan test-unit

test-integration:
	./scripts/demo.sh
	./scripts/test_resume.sh
	./scripts/test_corrupt_chunk.sh

test-integration-optional:
	@if command -v docker >/dev/null 2>&1 && docker info >/dev/null 2>&1; then \
		$(MAKE) test-integration; \
	else \
		echo "docker not available/running; skipping integration tests (run 'make test-integration' when docker is ready)."; \
	fi

demo-rarest:
	./scripts/demo_rarest.sh

tests/unit/test_codec: $(BUILD_MODE_STAMP) tests/unit/test_codec.c src/net/codec.c include/net/codec.h include/net/proto.h
	@mkdir -p tests/unit
	$(CC) tests/unit/test_codec.c src/net/codec.c $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@

p1tests: pkgmain
	chmod +x p1test.sh
	find tests/legacy/part1 -name "run_test.sh" -exec chmod +x {} \;
	./p1test.sh

p2tests: btide
	chmod +x p2test.sh
	find tests/legacy/part2 -name "run_test.sh" -exec chmod +x {} \;
	./p2test.sh

clean:
	rm -f pkgmain pkgchecker btide btided btidectl pkgmake
	rm -f tests/unit/test_codec
	rm -f *.o
	rm -rf objs/ .tmp/
	rm -f bench/results/*.json bench/results/*.csv

CC ?= cc
CPPFLAGS ?=
CFLAGS ?= -O2 -std=c17 -Wall -Wextra -Wpedantic
LDFLAGS ?=
LDLIBS ?=

BIN := build/memory_sim
TEST_BIN := build/core_test
FAILURE_TEST_BIN := build/model_failure_test
NEXT_TEST_BIN := build/next_fit_test
QUERY_TEST_BIN := build/query_test
PAGE_TEST_BIN := build/page_region_test
PAGE_FAULT_TEST_BIN := build/page_region_fault_test
SOURCES := $(wildcard src/*.c src/core/*.c src/platform/*.c src/presentation/*.c)
OBJECTS := $(patsubst src/%.c,build/%.o,$(SOURCES))
DEPS := $(OBJECTS:.o=.d)

.PHONY: all test clean
all: $(BIN)

$(BIN): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -MMD -MP -c -o $@ $<

$(TEST_BIN): tests/core_test.c src/core/model.c src/core/allocation.c src/core/release.c src/presentation/text.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(NEXT_TEST_BIN): tests/next_fit_test.c src/core/model.c src/core/allocation.c src/core/release.c src/presentation/text.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(QUERY_TEST_BIN): tests/query_test.c src/core/model.c src/core/allocation.c src/core/release.c src/core/query.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(PAGE_TEST_BIN): tests/page_region_test.c src/platform/page_region.c src/presentation/text.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/page_region_fault.o: src/platform/page_region.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -Dmmap=page_test_mmap -Dmadvise=page_test_madvise -Dmunmap=page_test_munmap -c -o $@ $<

$(PAGE_FAULT_TEST_BIN): tests/page_region_fault_test.c build/page_region_fault.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/model_fault.o: src/core/model.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -Dmalloc=model_test_malloc -c -o $@ $<

build/allocation_fault.o: src/core/allocation.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -Dmalloc=model_test_malloc -c -o $@ $<

build/release_fault.o: src/core/release.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -Dmalloc=model_test_malloc -c -o $@ $<

$(FAILURE_TEST_BIN): tests/model_failure_test.c build/model_fault.o build/allocation_fault.o build/release_fault.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

test: all $(TEST_BIN) $(FAILURE_TEST_BIN) $(NEXT_TEST_BIN) $(QUERY_TEST_BIN) $(PAGE_TEST_BIN) $(PAGE_FAULT_TEST_BIN)
	@./$(BIN) --help >/dev/null
	@./$(TEST_BIN)
	@./$(FAILURE_TEST_BIN)
	@./$(NEXT_TEST_BIN)
	@./$(QUERY_TEST_BIN)
	@./$(PAGE_TEST_BIN)
	@./$(PAGE_FAULT_TEST_BIN)

clean:
	rm -rf build

-include $(DEPS)

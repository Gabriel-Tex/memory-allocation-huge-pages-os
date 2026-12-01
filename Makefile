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
PAGE_INSPECTION_TEST_BIN := build/page_inspection_test
BENCHMARK_TEST_BIN := build/benchmark_test
SESSION_TEST_BIN := build/session_test
SESSION_FAULT_TEST_BIN := build/session_fault_test
COMPACTION_TEST_BIN := build/compaction_test
COMMAND_TEST_BIN := build/command_test
EXECUTION_TEST_BIN := build/execution_test
PLAYER_TEST_BIN := build/player_test
VISUAL_TEST_BIN := build/visual_test
PLAYER_FAULT_TEST_BIN := build/player_fault_test
SOURCES := $(wildcard src/*.c src/app/*.c src/core/*.c src/platform/*.c src/presentation/*.c)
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

$(PAGE_INSPECTION_TEST_BIN): tests/page_inspection_test.c src/platform/page_inspection.c src/platform/page_region.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BENCHMARK_TEST_BIN): tests/benchmark_test.c src/app/benchmark.c src/app/session.c src/core/model.c src/core/allocation.c src/core/compaction.c src/core/release.c src/core/query.c src/platform/page_region.c src/platform/page_inspection.c src/platform/clock.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(SESSION_TEST_BIN): tests/session_test.c src/app/session.c src/core/model.c src/core/allocation.c src/core/compaction.c src/core/release.c src/core/query.c src/platform/page_region.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/session_fault.o: src/app/session.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -Dpage_region_write=session_test_write -Dpage_region_move=session_test_move -c -o $@ $<

$(SESSION_FAULT_TEST_BIN): tests/session_fault_test.c build/session_fault.o build/model_fault.o build/allocation_fault.o build/release_fault.o build/compaction_fault.o build/page_region_fault.o src/core/query.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(COMPACTION_TEST_BIN): tests/compaction_test.c src/core/model.c src/core/allocation.c src/core/release.c src/core/compaction.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(COMMAND_TEST_BIN): tests/command_test.c src/app/command.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(EXECUTION_TEST_BIN): tests/execution_test.c src/app/execution.c src/app/command.c src/app/session.c src/core/model.c src/core/allocation.c src/core/compaction.c src/core/release.c src/core/query.c src/platform/page_region.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(PLAYER_TEST_BIN): tests/player_test.c src/app/player.c src/app/execution.c src/app/command.c src/app/session.c src/core/model.c src/core/allocation.c src/core/compaction.c src/core/release.c src/core/query.c src/platform/page_region.c src/platform/page_inspection.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/player_fault.o: src/app/player.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -Dmalloc=player_test_malloc -Drealloc=player_test_realloc -c -o $@ $<

$(PLAYER_FAULT_TEST_BIN): tests/player_fault_test.c build/player_fault.o src/app/execution.c src/app/command.c src/app/session.c src/core/model.c src/core/allocation.c src/core/compaction.c src/core/release.c src/core/query.c src/platform/page_region.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(VISUAL_TEST_BIN): tests/visual_test.c src/presentation/visual.c src/presentation/text.c src/app/player.c src/app/execution.c src/app/command.c src/app/session.c src/core/model.c src/core/allocation.c src/core/compaction.c src/core/release.c src/core/query.c src/platform/page_region.c
	@mkdir -p build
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

build/compaction_fault.o: src/core/compaction.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -Dmalloc=model_test_malloc -c -o $@ $<

$(FAILURE_TEST_BIN): tests/model_failure_test.c build/model_fault.o build/allocation_fault.o build/release_fault.o build/compaction_fault.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc $(LDFLAGS) -o $@ $^ $(LDLIBS)

test: all $(TEST_BIN) $(FAILURE_TEST_BIN) $(NEXT_TEST_BIN) $(QUERY_TEST_BIN) $(PAGE_TEST_BIN) $(PAGE_FAULT_TEST_BIN) $(PAGE_INSPECTION_TEST_BIN) $(BENCHMARK_TEST_BIN) $(SESSION_TEST_BIN) $(SESSION_FAULT_TEST_BIN) $(COMPACTION_TEST_BIN) $(COMMAND_TEST_BIN) $(EXECUTION_TEST_BIN) $(PLAYER_TEST_BIN) $(PLAYER_FAULT_TEST_BIN) $(VISUAL_TEST_BIN)
	@./$(BIN) --help >/dev/null
	@./$(TEST_BIN)
	@./$(FAILURE_TEST_BIN)
	@./$(NEXT_TEST_BIN)
	@./$(QUERY_TEST_BIN)
	@./$(PAGE_TEST_BIN)
	@./$(PAGE_FAULT_TEST_BIN)
	@./$(PAGE_INSPECTION_TEST_BIN)
	@./$(BENCHMARK_TEST_BIN)
	@./$(SESSION_TEST_BIN)
	@./$(SESSION_FAULT_TEST_BIN)
	@./$(COMPACTION_TEST_BIN)
	@./$(COMMAND_TEST_BIN)
	@./$(EXECUTION_TEST_BIN)
	@./$(PLAYER_TEST_BIN)
	@./$(PLAYER_FAULT_TEST_BIN)
	@./$(VISUAL_TEST_BIN)
	@sh tests/cli_test.sh
	@sh tests/run_test.sh
	@python3 tests/visual_control_test.py
	@python3 tests/examples_test.py

clean:
	rm -rf build

-include $(DEPS)

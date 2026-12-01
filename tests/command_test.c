#include "app/command.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void check_command(const char *text, command_kind kind, int64_t value)
{
    command parsed = {0};
    command_parse_result result = command_parse_line(text, 7, &parsed);
    assert(result.status == COMMAND_PARSE_OK);
    assert(parsed.kind == kind && parsed.value == value && parsed.line_number == 7);
    assert(strcmp(parsed.source, text) == 0);
    command_dispose(&parsed);
}

static void test_lines(void)
{
    check_command("init 64", COMMAND_INIT, 64);
    check_command("freeid -1", COMMAND_FREE_ID, -1);
    check_command("freeaddr +18", COMMAND_FREE_ADDR, 18);
    check_command("show", COMMAND_SHOW, 0);
    check_command("stats", COMMAND_STATS, 0);
    check_command("init -9223372036854775808", COMMAND_INIT, INT64_MIN);
    check_command("init 9223372036854775807", COMMAND_INIT, INT64_MAX);
    const char *fits[] = {"first", "best", "worst", "next"};
    for (size_t i = 0; i < 4; ++i) {
        char line[32];
        snprintf(line, sizeof(line), "alloc 8 %s", fits[i]);
        command parsed = {0};
        assert(command_parse_line(line, 0, &parsed).status == COMMAND_PARSE_OK);
        assert(parsed.kind == COMMAND_ALLOC && parsed.fit == (session_fit)i);
        command_dispose(&parsed);
    }
    const char *options[] = {"end", "init", "opt"};
    for (size_t i = 0; i < 3; ++i) {
        char line[32];
        snprintf(line, sizeof(line), "defrag %s", options[i]);
        command parsed = {0};
        assert(command_parse_line(line, 0, &parsed).status == COMMAND_PARSE_OK);
        assert(parsed.kind == COMMAND_DEFRAG && parsed.option == (session_compact_option)i);
        command_dispose(&parsed);
    }
    command parsed = {0};
    assert(command_parse_line(" \t# comentário", 2, &parsed).status == COMMAND_PARSE_SKIP);
    assert(command_parse_line(" \t\r\n", 3, &parsed).status == COMMAND_PARSE_SKIP);
    assert(command_parse_line("  alloc  3  first  \n", 4, &parsed).status == COMMAND_PARSE_OK);
    assert(strcmp(parsed.source, "alloc  3  first") == 0);
    command_dispose(&parsed);
    assert(command_parse_line("foo 1", 5, &parsed).status == COMMAND_PARSE_UNKNOWN);
    assert(command_parse_line("alloc 1", 5, &parsed).status == COMMAND_PARSE_ARITY);
    assert(command_parse_line("alloc 1 first extra", 5, &parsed).status == COMMAND_PARSE_ARITY);
    assert(command_parse_line("stats now", 5, &parsed).status == COMMAND_PARSE_ARITY);
    assert(command_parse_line("alloc 2.5 first", 5, &parsed).status == COMMAND_PARSE_INTEGER);
    assert(command_parse_line("alloc --2 first", 5, &parsed).status == COMMAND_PARSE_INTEGER);
    assert(command_parse_line("init 9223372036854775808", 5, &parsed).status == COMMAND_PARSE_RANGE);
    assert(command_parse_line("init -9223372036854775809", 5, &parsed).status == COMMAND_PARSE_RANGE);
    assert(command_parse_line("alloc 2 unknown", 5, &parsed).status == COMMAND_PARSE_ALGORITHM);
    assert(command_parse_line("defrag unknown", 5, &parsed).status == COMMAND_PARSE_OPTION);
}

static void test_script(void)
{
    FILE *input = tmpfile();
    assert(input != NULL);
    assert(fputs("# exemplo\n\ninit 64\nalloc 8 first\nfreeid 99\nstats\n", input) >= 0);
    rewind(input);
    command_script script = {0};
    assert(command_load_script(input, &script).status == COMMAND_PARSE_OK);
    assert(script.count == 4);
    assert(script.items[0].line_number == 3 && script.items[3].line_number == 6);
    command_script_dispose(&script);
    fclose(input);

    input = tmpfile();
    assert(input != NULL);
    assert(fputs("init 64\nalloc 8 first\nshow\nalloc 2 bogus\nfreeid 1\n", input) >= 0);
    rewind(input);
    command_parse_result result = command_load_script(input, &script);
    assert(result.status == COMMAND_PARSE_ALGORITHM && result.line_number == 4);
    assert(script.items == NULL && script.count == 0);
    fclose(input);

    input = tmpfile();
    assert(input != NULL);
    assert(fwrite("init 64\nshow\0\nstats\n", 1, 20, input) == 20);
    rewind(input);
    result = command_load_script(input, &script);
    assert(result.status == COMMAND_PARSE_ENCODING && result.line_number == 2);
    fclose(input);
}

int main(void)
{
    test_lines();
    test_script();
    puts("US-15: parser e validação integral de roteiros válidos");
    return 0;
}

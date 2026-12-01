#define _POSIX_C_SOURCE 200809L
#include "command.h"

#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *start;
    size_t size;
} command_token;

static int token_equals(command_token token, const char *word)
{
    size_t length = strlen(word);
    return token.size == length && memcmp(token.start, word, length) == 0;
}

static int command_kind_for(command_token token, command_kind *kind, size_t *arguments)
{
    static const struct {
        const char *name;
        command_kind kind;
        size_t arguments;
    } names[] = {
        {"init", COMMAND_INIT, 1}, {"alloc", COMMAND_ALLOC, 2},
        {"freeid", COMMAND_FREE_ID, 1}, {"freeaddr", COMMAND_FREE_ADDR, 1},
        {"show", COMMAND_SHOW, 0}, {"stats", COMMAND_STATS, 0},
        {"defrag", COMMAND_DEFRAG, 1},
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        if (token_equals(token, names[i].name)) {
            *kind = names[i].kind;
            *arguments = names[i].arguments;
            return 1;
        }
    }
    return 0;
}

static command_parse_status command_integer(command_token token, int64_t *value)
{
    size_t index = 0;
    int negative = 0;
    if (token.size != 0 && (token.start[0] == '+' || token.start[0] == '-')) {
        negative = token.start[0] == '-';
        index = 1;
    }
    if (index == token.size) {
        return COMMAND_PARSE_INTEGER;
    }
    uint64_t magnitude = 0;
    uint64_t limit = negative ? (uint64_t)INT64_MAX + 1u : (uint64_t)INT64_MAX;
    for (; index < token.size; ++index) {
        unsigned char digit = (unsigned char)token.start[index];
        if (digit < '0' || digit > '9') {
            return COMMAND_PARSE_INTEGER;
        }
        unsigned int value_digit = digit - '0';
        if (magnitude > (limit - value_digit) / 10u) {
            return COMMAND_PARSE_RANGE;
        }
        magnitude = magnitude * 10u + value_digit;
    }
    *value = negative && magnitude == (uint64_t)INT64_MAX + 1u
                 ? INT64_MIN
                 : negative ? -(int64_t)magnitude : (int64_t)magnitude;
    return COMMAND_PARSE_OK;
}

static int command_fit_for(command_token token, session_fit *fit)
{
    static const struct { const char *name; session_fit fit; } names[] = {
        {"first", SESSION_FIRST}, {"best", SESSION_BEST},
        {"worst", SESSION_WORST}, {"next", SESSION_NEXT},
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        if (token_equals(token, names[i].name)) {
            *fit = names[i].fit;
            return 1;
        }
    }
    return 0;
}

static int command_option_for(command_token token, session_compact_option *option)
{
    static const struct { const char *name; session_compact_option option; } names[] = {
        {"init", SESSION_COMPACT_INIT}, {"end", SESSION_COMPACT_END},
        {"opt", SESSION_COMPACT_OPT},
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        if (token_equals(token, names[i].name)) {
            *option = names[i].option;
            return 1;
        }
    }
    return 0;
}

void command_dispose(command *item)
{
    if (item != NULL) {
        free(item->source);
        *item = (command){0};
    }
}

void command_script_dispose(command_script *script)
{
    if (script != NULL) {
        for (size_t i = 0; i < script->count; ++i) {
            command_dispose(&script->items[i]);
        }
        free(script->items);
        *script = (command_script){0};
    }
}

/* Rejeita UTF-8 incompleto, formas longas, substitutos e pontos fora de Unicode. */
static int command_valid_utf8(const unsigned char *bytes, size_t length)
{
    for (size_t i = 0; i < length;) {
        unsigned char first = bytes[i];
        if (first == 0) {
            return 0;
        }
        if (first < 0x80) {
            ++i;
            continue;
        }
        size_t continuation;
        unsigned char second_min = 0x80;
        unsigned char second_max = 0xBF;
        if (first >= 0xC2 && first <= 0xDF) {
            continuation = 1;
        } else if (first >= 0xE0 && first <= 0xEF) {
            continuation = 2;
            if (first == 0xE0) second_min = 0xA0;
            if (first == 0xED) second_max = 0x9F;
        } else if (first >= 0xF0 && first <= 0xF4) {
            continuation = 3;
            if (first == 0xF0) second_min = 0x90;
            if (first == 0xF4) second_max = 0x8F;
        } else {
            return 0;
        }
        if (continuation > length - i - 1 ||
            bytes[i + 1] < second_min || bytes[i + 1] > second_max) {
            return 0;
        }
        for (size_t j = 2; j <= continuation; ++j) {
            if (bytes[i + j] < 0x80 || bytes[i + j] > 0xBF) {
                return 0;
            }
        }
        i += continuation + 1;
    }
    return 1;
}

command_parse_result command_parse_line(const char *line, size_t line_number, command *out)
{
    command_parse_result answer = {.status = COMMAND_PARSE_RESOURCE,
                                   .line_number = line_number};
    if (line == NULL || out == NULL) {
        return answer;
    }
    *out = (command){0};
    const char *cursor = line;
    while (isspace((unsigned char)*cursor)) {
        ++cursor;
    }
    if (*cursor == '\0' || *cursor == '#') {
        answer.status = COMMAND_PARSE_SKIP;
        return answer;
    }
    command_token tokens[3] = {{0}};
    size_t count = 0;
    const char *start = cursor;
    while (*cursor != '\0') {
        while (isspace((unsigned char)*cursor)) {
            ++cursor;
        }
        if (*cursor == '\0') {
            break;
        }
        const char *begin = cursor;
        while (*cursor != '\0' && !isspace((unsigned char)*cursor)) {
            ++cursor;
        }
        if (count < sizeof(tokens) / sizeof(tokens[0])) {
            tokens[count] = (command_token){.start = begin, .size = (size_t)(cursor - begin)};
        }
        ++count;
    }
    size_t arguments = 0;
    if (!command_kind_for(tokens[0], &answer.kind, &arguments)) {
        answer.status = COMMAND_PARSE_UNKNOWN;
        return answer;
    }
    answer.expected = arguments;
    answer.received = count - 1;
    if (answer.received != arguments) {
        answer.status = COMMAND_PARSE_ARITY;
        return answer;
    }
    command item = {.kind = answer.kind, .line_number = line_number};
    if (answer.kind == COMMAND_INIT || answer.kind == COMMAND_ALLOC ||
        answer.kind == COMMAND_FREE_ID || answer.kind == COMMAND_FREE_ADDR) {
        answer.status = command_integer(tokens[1], &item.value);
        if (answer.status != COMMAND_PARSE_OK) {
            return answer;
        }
    }
    if (answer.kind == COMMAND_ALLOC && !command_fit_for(tokens[2], &item.fit)) {
        answer.status = COMMAND_PARSE_ALGORITHM;
        return answer;
    }
    if (answer.kind == COMMAND_DEFRAG && !command_option_for(tokens[1], &item.option)) {
        answer.status = COMMAND_PARSE_OPTION;
        return answer;
    }
    size_t length = (size_t)(cursor - start);
    while (length != 0 && isspace((unsigned char)start[length - 1])) {
        --length;
    }
    if (length == SIZE_MAX) {
        answer.status = COMMAND_PARSE_RESOURCE;
        return answer;
    }
    item.source = malloc(length + 1);
    if (item.source == NULL) {
        answer.status = COMMAND_PARSE_RESOURCE;
        return answer;
    }
    memcpy(item.source, start, length);
    item.source[length] = '\0';
    *out = item;
    answer.status = COMMAND_PARSE_OK;
    return answer;
}

command_parse_result command_load_script(FILE *input, command_script *out)
{
    command_parse_result answer = {.status = COMMAND_PARSE_RESOURCE};
    if (input == NULL || out == NULL) {
        return answer;
    }
    command_script candidate = {0};
    size_t capacity = 0;
    char *line = NULL;
    size_t line_capacity = 0;
    size_t number = 0;
    for (;;) {
        ssize_t length = getline(&line, &line_capacity, input);
        if (length < 0) {
            if (ferror(input)) {
                answer.status = COMMAND_PARSE_IO;
            } else {
                answer.status = COMMAND_PARSE_OK;
            }
            break;
        }
        if (number == SIZE_MAX ||
            !command_valid_utf8((const unsigned char *)line, (size_t)length)) {
            answer.status = number == SIZE_MAX ? COMMAND_PARSE_RANGE : COMMAND_PARSE_ENCODING;
            answer.line_number = number == SIZE_MAX ? number : number + 1;
            break;
        }
        ++number;
        command item = {0};
        answer = command_parse_line(line, number, &item);
        if (answer.status == COMMAND_PARSE_SKIP) {
            continue;
        }
        if (answer.status != COMMAND_PARSE_OK) {
            break;
        }
        if (candidate.count == capacity) {
            if (capacity > SIZE_MAX / 2 ||
                capacity * 2 + 8 > SIZE_MAX / sizeof(*candidate.items)) {
                command_dispose(&item);
                answer.status = COMMAND_PARSE_RESOURCE;
                break;
            }
            size_t next_capacity = capacity * 2 + 8;
            command *next = realloc(candidate.items, next_capacity * sizeof(*next));
            if (next == NULL) {
                command_dispose(&item);
                answer.status = COMMAND_PARSE_RESOURCE;
                break;
            }
            candidate.items = next;
            capacity = next_capacity;
        }
        candidate.items[candidate.count++] = item;
    }
    free(line);
    if (answer.status == COMMAND_PARSE_OK) {
        *out = candidate;
    } else {
        command_script_dispose(&candidate);
    }
    return answer;
}

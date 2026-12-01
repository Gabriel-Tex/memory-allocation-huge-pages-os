#define _POSIX_C_SOURCE 200809L
#include "cli.h"

#include "app/command.h"
#include "app/execution.h"
#include "text.h"

#include <stdint.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int cli_run_interactive(FILE *input, FILE *output, page_mode mode)
{
    if (input == NULL || output == NULL ||
        (mode != PAGE_MODE_NORMAL && mode != PAGE_MODE_HUGE)) {
        return 1;
    }
    session current = {.mode = mode};
    char *line = NULL;
    size_t capacity = 0;
    int exit_status = 0;
    int interactive = isatty(fileno(input));
    for (;;) {
        if (interactive && (fputs("> ", output) == EOF || fflush(output) == EOF)) {
            exit_status = 1;
            break;
        }
        ssize_t length = getline(&line, &capacity, input);
        if (length < 0) {
            exit_status = ferror(input) ? 1 : 0;
            break;
        }
        if (memchr(line, '\0', (size_t)length) != NULL) {
            if (fputs("Erro: byte NUL inválido no comando\n", output) == EOF) {
                exit_status = 1;
                break;
            }
            continue;
        }
        command item = {0};
        command_parse_result parsed = command_parse_line(line, 0, &item);
        if (parsed.status == COMMAND_PARSE_SKIP) {
            continue;
        }
        if (parsed.status != COMMAND_PARSE_OK) {
            if (text_print_parse_error(output, parsed) != 0) {
                exit_status = 1;
                break;
            }
            continue;
        }
        session_execution_result result = session_execute(&current, &item);
        command_dispose(&item);
        int printed = text_print_execution(output, &result, &current, 0);
        session_execution_result_dispose(&result);
        if (printed != 0) {
            exit_status = 1;
            break;
        }
    }
    free(line);
    session_status disposed = session_dispose(&current);
    if (disposed.page.status != PAGE_OK) {
        char message[256];
        int count = text_page_message(disposed.page, mode, message, sizeof(message));
        if (count >= 0 && (size_t)count < sizeof(message)) {
            fprintf(output, "%s\n", message);
        }
        exit_status = 1;
    }
    if (fflush(output) == EOF) {
        exit_status = 1;
    }
    return exit_status;
}

int cli_run_script(const char *path, FILE *output, page_mode mode)
{
    if (path == NULL || output == NULL ||
        (mode != PAGE_MODE_NORMAL && mode != PAGE_MODE_HUGE)) {
        return 1;
    }
    FILE *input = fopen(path, "rb");
    if (input == NULL) {
        fprintf(output, "Erro: não foi possível ler o roteiro '%s': %s\n",
                path, strerror(errno));
        return 1;
    }
    command_script script = {0};
    command_parse_result parsed = command_load_script(input, &script);
    int read_errno = errno;
    int close_status = fclose(input);
    if (parsed.status != COMMAND_PARSE_OK || close_status == EOF) {
        if (parsed.status == COMMAND_PARSE_IO) {
            fprintf(output, "Erro: não foi possível ler o roteiro '%s': %s\n",
                    path, strerror(read_errno != 0 ? read_errno : EIO));
        } else if (parsed.status != COMMAND_PARSE_OK) {
            text_print_parse_error(output, parsed);
        } else {
            fprintf(output, "Erro: não foi possível concluir a leitura do roteiro '%s'\n", path);
            command_script_dispose(&script);
        }
        return 1;
    }
    session current = {.mode = mode};
    int exit_status = 0;
    for (size_t i = 0; i < script.count; ++i) {
        session_execution_result result = session_execute(&current, &script.items[i]);
        int printed = text_print_execution(output, &result, &current, 1);
        session_execution_result_dispose(&result);
        if (printed != 0) {
            exit_status = 1;
            break;
        }
    }
    session_status disposed = session_dispose(&current);
    if (disposed.page.status != PAGE_OK) {
        char message[256];
        int count = text_page_message(disposed.page, mode, message, sizeof(message));
        if (count >= 0 && (size_t)count < sizeof(message)) {
            fprintf(output, "%s\n", message);
        }
        exit_status = 1;
    }
    command_script_dispose(&script);
    if (fflush(output) == EOF) {
        exit_status = 1;
    }
    return exit_status;
}

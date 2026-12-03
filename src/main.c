#include "presentation/cli.h"
#include "presentation/benchmark.h"
#include "presentation/visual.h"

#include <stdio.h>
#include <string.h>

// grep Hugepagesize /proc/meminfo
// sudo sysctl -w vm.nr_hugepages=106
// grep -E 'HugePages_(Total|Free|Rsvd)' /proc/meminfo


int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        puts("Uso: memory_sim [--pages normal|huge] cli");
        puts("     memory_sim [--pages normal|huge] run ARQUIVO");
        puts("     memory_sim [--pages normal|huge] visual [ARQUIVO]");
        puts("     memory_sim bench");
        puts("     memory_sim --help");
        return 0;
    }
    int argument = 1;
    page_mode mode = PAGE_MODE_NORMAL;
    if (argc > argument && strcmp(argv[argument], "--pages") == 0) {
        if (argc <= argument + 1) {
            fputs("Erro: informe normal ou huge após --pages\n", stderr);
            return 2;
        }
        if (strcmp(argv[argument + 1], "normal") == 0) {
            mode = PAGE_MODE_NORMAL;
        } else if (strcmp(argv[argument + 1], "huge") == 0) {
            mode = PAGE_MODE_HUGE;
        } else {
            fputs("Erro: modo de página desconhecido\n", stderr);
            return 2;
        }
        argument += 2;
    }
    if ((argc == argument ||
         (argc == argument + 1 && strcmp(argv[argument], "cli") == 0))) {
        return cli_run_interactive(stdin, stdout, mode);
    }
    if (argc == argument + 2 && strcmp(argv[argument], "run") == 0) {
        return cli_run_script(argv[argument + 1], stdout, mode);
    }
    if (argc >= argument + 1 && argc <= argument + 2 &&
        strcmp(argv[argument], "visual") == 0) {
        return visual_run(argc == argument + 2 ? argv[argument + 1] : NULL, mode);
    }
    if (argc == argument + 1 && argument == 1 && strcmp(argv[argument], "bench") == 0) {
        benchmark_report report;
        int status = benchmark_run(&report);
        benchmark_print(stdout, &report);
        return status == 0 && report.equivalent ? 0 : 1;
    }
    fputs("Uso: memory_sim [--pages normal|huge] cli\n"
          "     memory_sim [--pages normal|huge] run ARQUIVO\n"
          "     memory_sim [--pages normal|huge] visual [ARQUIVO]\n"
          "     memory_sim bench\n", stderr);
    return 2;
}

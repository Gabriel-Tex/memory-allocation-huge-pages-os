#include "benchmark.h"

#include "presentation/text.h"

#include <inttypes.h>
#include <string.h>
#include <sys/utsname.h>

static double benchmark_median(const double values[BENCHMARK_REPETITIONS])
{
    double copy[BENCHMARK_REPETITIONS];
    memcpy(copy, values, sizeof(copy));
    for (size_t i = 1; i < BENCHMARK_REPETITIONS; ++i) {
        double value = copy[i];
        size_t j = i;
        while (j > 0 && copy[j - 1] > value) {
            copy[j] = copy[j - 1];
            --j;
        }
        copy[j] = value;
    }
    return copy[BENCHMARK_REPETITIONS / 2];
}

static void benchmark_machine(FILE *output)
{
    struct utsname machine;
    if (uname(&machine) == 0) fprintf(output, "Kernel: %s %s\n", machine.sysname, machine.release);
    FILE *file = fopen("/proc/cpuinfo", "r");
    if (file != NULL) {
        char line[512];
        while (fgets(line, sizeof(line), file) != NULL) {
            if (strncmp(line, "model name", 10) == 0) {
                char *name = strchr(line, ':');
                if (name != NULL) fprintf(output, "CPU:%s", name + 1);
                break;
            }
        }
        fclose(file);
    }
    file = fopen("/proc/meminfo", "r");
    if (file != NULL) {
        char line[256];
        while (fgets(line, sizeof(line), file) != NULL) {
            if (strncmp(line, "HugePages_Total:", 16) == 0 ||
                strncmp(line, "HugePages_Free:", 15) == 0 ||
                strncmp(line, "Hugepagesize:", 13) == 0) fputs(line, output);
        }
        fclose(file);
    }
}

void benchmark_print(FILE *output, const benchmark_report *report)
{
    if (output == NULL || report == NULL) return;
    fprintf(output, "Carga: 212 MiB lógicos; %u passagens; stride %u B; "
                    "repetições %u; %" PRIu64 " escritas por repetição\n",
            BENCHMARK_PASSAGES, BENCHMARK_STRIDE, BENCHMARK_REPETITIONS,
            report->accesses_per_repetition);
    fputs("Ordem: normal/HugeTLB, HugeTLB/normal, normal/HugeTLB (quando ambos disponíveis)\n",
          output);
    benchmark_machine(output);
    for (size_t mode = 0; mode < 2; ++mode) {
        const benchmark_mode_report *current = &report->mode[mode];
        const char *name = mode == 0 ? "Normal" : "HugeTLB";
        if (!current->ready) {
            if (current->mapping.status != PAGE_OK) {
                char message[192];
                text_page_message(current->mapping, mode == 0 ? PAGE_MODE_NORMAL : PAGE_MODE_HUGE,
                                  message, sizeof(message));
                fprintf(output, "%s: indisponível: %s\n", name, message);
            } else {
                fprintf(output, "%s: comparação inválida: %s", name,
                        page_inspect_reason(current->inspection.status));
                if (current->inspection.system_errno != 0)
                    fprintf(output, " (errno %d)", current->inspection.system_errno);
                fputc('\n', output);
            }
            continue;
        }
        fprintf(output, "%s: mapeado %zu B; página observada %zu KiB "
                        "(MMU %zu KiB; %s)\n", name, current->mapped_size,
                current->inspection.kernel_page_size / 1024,
                current->inspection.mmu_page_size / 1024,
                mode == 0 ? "nh" : "ht");
        for (size_t repetition = 0; repetition < BENCHMARK_REPETITIONS; ++repetition)
            fprintf(output, "  repetição %zu: %.9f s\n", repetition + 1,
                    current->seconds[repetition]);
        if (current->data_valid) {
            fprintf(output, "  mediana: %.9f s; resumo FNV-1a: %016" PRIx64 "\n",
                    benchmark_median(current->seconds), current->hash);
        } else {
            fprintf(output, "  dados: verificação falhou; comparação inválida\n");
        }
    }
    if (report->clock_error != 0)
        fprintf(output, "Relógio monotônico falhou (errno %d).\n", report->clock_error);
    if (report->equivalent) {
        double normal = benchmark_median(report->mode[0].seconds);
        double huge = benchmark_median(report->mode[1].seconds);
        if (huge < normal) fprintf(output, "HugeTLB foi %.2f%% mais rápido nesta carga.\n",
                                   100.0 * (normal - huge) / normal);
        else fprintf(output, "Nenhum ganho de HugeTLB observado nesta carga.\n");
    } else {
        fputs("Comparação não validada: ambos os mapeamentos e resumos equivalentes são necessários.\n",
              output);
    }
}

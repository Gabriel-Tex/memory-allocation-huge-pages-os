#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <string.h>

#define BUFFER_SIZE (212*1024*1024)
#define NUM_ITERATIONS 5000

//Configurar Huge Pages: sudo sysctl -w vm.nr_hugepages=800
//Verificar quantidade alocada: cat /proc/meminfo |grep Huge

double get_time_sec()
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec * 1e-9;
}

int main()
{
  char *std_buf = malloc(BUFFER_SIZE);
  char *huge_buf = mmap(NULL, BUFFER_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS  | MAP_HUGETLB, -1, 0);
  
  memset(std_buf, 0, BUFFER_SIZE);
  memset(huge_buf, 0, BUFFER_SIZE);
  
  size_t stride = 4096;
  size_t elements = BUFFER_SIZE/stride;
  
  double start = get_time_sec();
  for(int iter = 0; iter < NUM_ITERATIONS; iter++)
  {
    for(size_t i = 0; i < elements; i++)
      std_buf[i*stride] = (char)(iter+i);
  }
  double time_std = get_time_sec() - start;
  
  start = get_time_sec();
  for(int iter = 0; iter < NUM_ITERATIONS; iter++)
  {
    for(size_t i = 0; i < elements; i++)
      huge_buf[i*stride] = (char)(iter+i);
  }
  double time_huge = get_time_sec() - start;
  
  printf("Tempo page 4KB: %.3f\n", time_std);
  printf("Tempo page 2MB: %.3f\n", time_huge);
  
  free(std_buf);
  munmap(huge_buf, BUFFER_SIZE);
  
  return 0;
}



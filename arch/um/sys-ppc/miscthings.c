#include <linux/config.h>
#include <linux/threads.h>

unsigned int local_bh_count[NR_CPUS];
unsigned long isa_io_base = 0;

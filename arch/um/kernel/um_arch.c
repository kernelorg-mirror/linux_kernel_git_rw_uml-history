/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/sched.h"
#include "linux/mm.h"
#include "linux/types.h"
#include "linux/tty.h"
#include "linux/init.h"
#include "linux/bootmem.h"
#include "linux/spinlock.h"
#include "linux/utsname.h"
#include "asm/page.h"
#include "asm/pgtable.h"
#include "asm/ptrace.h"
#include "asm/elf.h"
#include "asm/user.h"
#include "ubd_user.h"
#include "asm/current.h"
#include "user_util.h"
#include "kern_util.h"
#include "kern.h"
#include "mprot.h"

unsigned long _stext;

#define COMMAND_LINE_SIZE 256
#define DEFAULT_COMMAND_LINE "root=/dev/ubd0"

char saved_command_line[COMMAND_LINE_SIZE];

unsigned long thread_saved_pc(struct thread_struct *thread)
{
	panic("Someone should implement thread_saved_pc");
	return(0);
}

int get_cpuinfo(char * buffer){
	char *p = buffer;
	p += sprintf(p, "processor\t: user-mode\n");
	p += sprintf(p, "bogomips\t: %lu.%02lu\n",
			loops_per_jiffy/(500000/HZ),
			(loops_per_jiffy/(5000/HZ)) % 100);
	p += sprintf(p, "host\t\t: %s\n", host_info);

	return(strlen(buffer));
}

pte_t * __bad_pagetable(void)
{
	panic("Someone should implement __bad_pagetable");
	return(NULL);
}

extern void start_kernel(void);

extern int debug;
extern int debug_stop;

static int start_kernel_proc(void *unused)
{
	int pid;

	block_signals();
	pid = getpid();
	block_signals();
#ifdef __SMP__
	cpu_tasks[0].pid = pid;
	cpu_tasks[0].task = current;
	smp_num_cpus = 1;
#else
	current_task = &init_task_union.task;
#endif
	if(debug) stop_pid(getpid());
	start_kernel();
	return(0);
}

#define XSTRING(s) #s
#define STRING(s) XSTRING(s)

int physmem_fd = -1;

extern unsigned long high_physmem;

unsigned long physmem;
unsigned long start_vm;
unsigned long end_vm;
int physmem_inode;

int ncpus = 1;

static void add_arg(char *cmd_line, char *arg)
{
	if (strlen(cmd_line) + strlen(arg) + 1 > COMMAND_LINE_SIZE) {
		printf("add_arg: Too much command line!\n");
		exit(1);
	}
	if(strlen(cmd_line) > 0) strcat(cmd_line, " ");
	strcat(cmd_line, arg);
}

#define PFN_UP(x)	(((x) + PAGE_SIZE-1) >> PAGE_SHIFT)
#define PFN_DOWN(x)	((x) >> PAGE_SHIFT)
#define PFN_PHYS(x)	((x) << PAGE_SHIFT)

static char *argv1_begin = NULL;
static char *argv1_end = NULL;

#define ROUND_UP(addr) ROUND_DOWN(((unsigned long) addr) + PAGE_SIZE - 1)
#define ROUND_DOWN(addr) ((void *)(((unsigned long) addr) & PAGE_MASK))

void set_cmdline(char *cmd)
{
	strcpy(argv1_begin, "[");
	strncat(argv1_begin, cmd, argv1_end - argv1_begin - strlen("[]"));
	strcat(argv1_begin, "]");
	memset(argv1_begin + strlen(argv1_begin), '\0', 
	       argv1_end - argv1_begin - strlen(argv1_begin));  
}

extern unsigned long _stext, _etext, _sdata, _edata, __bss_start, _end;
extern int debug_trace;

void *brk_start;
int brk_fd;

int linux_main(int argc, char **argv)
{
	unsigned long start_pfn, end_pfn, bootmap_size;
	unsigned long physmem_size, virtmem_size;
	unsigned int i, have_root, add;
	char *retptr;
	void *sp;

	remap_data(ROUND_DOWN(&_stext), ROUND_UP(&_etext));
	remap_data(ROUND_DOWN(&_sdata), ROUND_UP(&_edata));
	brk_start = sbrk(0);
	remap_data(ROUND_DOWN(&__bss_start), ROUND_UP(brk_start));
	last_brk = (void *) brk_start;
	brk_fd = create_vm_file(0);

	/* Create fake command line from argv[]. */
	have_root = 0;
	physmem_size = 16 * 1024 * 1024;
	virtmem_size = physmem_size;
	for (i = 1; i < argc; i++){
		if((i == 1) && (argv[i][0] == ' ')) continue;
		add = 1;
		if(!strncmp(argv[i], "root=", strlen("root="))) have_root = 1;
		else if(!strncmp(argv[i], "mem=", strlen("mem="))) 
			physmem_size = memparse(argv[i] + strlen("mem="), 
						&retptr);
#ifdef __SMP__
		else if(!strncmp(argv[i], "ncpus=", strlen("ncpus=")))
			ncpus = strtoul(argv[i] + strlen("ncpus="), NULL, 10);
#endif
		else if(!strcmp(argv[i], "debugtrace")) debug_trace = 1;
		else if(!strncmp(argv[i], "debug", strlen("debug"))){
			debug = 1;
			debug_stop = 1;
			if(!strcmp(argv[i], "debug=go")){
				debug_stop = 0;
				add = 0;
			}
		}
		else if(!strncmp(argv[i], "gdb=", strlen("gdb=")))
			gdb_init = &argv[i][strlen("gdb=")];
		else if(!strcmp(argv[i], "--version")){
			printf("%s\n", system_utsname.release);
			exit(0);
		}
		if(add) add_arg(saved_command_line, argv[i]);
	}
	if(have_root == 0) add_arg(saved_command_line, DEFAULT_COMMAND_LINE);

	setup_machinename(system_utsname.machine);

	argv1_begin = argv[1];
	argv1_end = &argv[1][strlen(argv[1])];
  
	add_process_vmas();
	unblock_shlib_mem();
	physmem = setup_memory(physmem_size + VMALLOC_OFFSET + virtmem_size,
			       physmem_size, &physmem_fd, &physmem_inode);
	high_physmem = physmem + physmem_size;
	start_vm = physmem + physmem_size + VMALLOC_OFFSET;
	end_vm = start_vm + virtmem_size;
	add_perm_vma(physmem, end_vm, 'r', 'w', 'x', '-');

	start_pfn = PFN_UP(__pa(physmem));
	end_pfn = PFN_DOWN(__pa(high_physmem));
	bootmap_size = init_bootmem(start_pfn, end_pfn - start_pfn);
	free_bootmem(__pa(physmem) + bootmap_size, 
		     high_physmem - physmem - bootmap_size);

	init_task.thread.kernel_stack = (unsigned long) &init_task + 
		2 * PAGE_SIZE;
#ifndef __SMP__
	current = &init_task;
#endif
	protect(((unsigned long) &init_task) + PAGE_SIZE, PAGE_SIZE, 0, 0, 0);
	stack_protections(init_task.thread.kernel_stack, 2 * PAGE_SIZE);
	sp = (void *) init_task.thread.kernel_stack + 2 * PAGE_SIZE - 
		sizeof(unsigned long);
	return(signals(start_kernel_proc, sp));
}

static struct mm_struct init_real_mm = EMPTY_MM;

void setup_arch(char **cmdline_p)
{
	paging_init();
	*cmdline_p = saved_command_line;
	current->thread.real_mm = &init_real_mm;
	setup_hostinfo();
}

void check_bugs(void)
{
	return;
}

spinlock_t pid_lock = SPIN_LOCK_UNLOCKED;

void lock_pid(void)
{
	spin_lock(&pid_lock);
}

void unlock_pid(void)
{
	spin_unlock(&pid_lock);
}

/*
 * Overrides for Emacs so that we follow Linus's tabbing style.
 * Emacs will notice this stuff at the end of the file and automatically
 * adjust the settings for this buffer only.  This must remain at the end
 * of the file.
 * ---------------------------------------------------------------------------
 * Local variables:
 * c-file-style: "linux"
 * End:
 */

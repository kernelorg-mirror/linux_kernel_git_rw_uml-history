/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h> 
#include <sys/stat.h>
#include <sys/ptrace.h>
#include <ctype.h>
#include <signal.h>
#include <wait.h>
#include <errno.h>
#include <stdarg.h>
#include <sched.h>
#include <termios.h>
#include <string.h>
#include "proc_arch.h"
#include "user_util.h"
#include "kern_util.h"
#include "user.h"

int open_maps(void)
{
	int fd;
	char proc_map[sizeof("/proc/#####/maps")];

	sprintf(proc_map, "/proc/%d/maps", getpid());
	fd = open(proc_map, O_RDONLY, 0);
	if(fd < 0){
		perror("open_maps");
		exit(1);
	}
	return(fd);
}

static char *read_one_map(int fd, char *buf, int fixed, int var)
{
	int i, res;
	char *ptr, c;

	res = read(fd, buf, fixed);
	if(res == 0) return(NULL);
	else if(res < fixed){
		perror("Reading fixed portion of map");
		exit(1);
	}
	ptr = &buf[fixed];
	for(i=0;i<var;i++){
		res = read(fd, ptr, 1);
		if(res < 1){
			perror("Reading fixed portion of map");
			exit(1);
		}
		if(*ptr == ' '){
			*ptr = '\0';
			break;
		}
		else if(*ptr == '\n'){
			*ptr = '\0';
			return(buf);
		}
		ptr++;
	}
	do {
		res = read(fd, &c, 1);
		if(res < 1){
			perror("Reading variable portion of map");
			exit(1);
		}
	} while(c != '\n');
	return(buf);
}

#define MAP_FIXED_LEN (LONG_LEN + 1 + LONG_LEN + 1 + PERM_LEN + 1 + \
			   LONG_LEN + 1 + DEV_LEN + 1 + DEV_LEN + 1)
#define MAP_VAR_LEN (LONG_DEC_LEN)

int read_map(int fd, unsigned long *start_out, unsigned long *end_out,
	     char *r_out, char *w_out, char *x_out, char *p_out, 
	     unsigned long *offset_out, unsigned long *major_out, 
	     unsigned long *minor_out, unsigned int *inode_out)
{
	unsigned int inode;
	unsigned long start, end, major, minor, offset;
	char map_buf[MAP_FIXED_LEN + MAP_VAR_LEN], r, w, x, p;

	if(read_one_map(fd, map_buf, MAP_FIXED_LEN, MAP_VAR_LEN) == NULL)
		return(0);
	if(sscanf(map_buf, "%lx-%lx %c%c%c%c %lx %lx:%lx %d", &start, &end, &r, &w,
		  &x, &p, &offset, &major, &minor, &inode) != 10){
		perror("Scanning a map line");
		exit(1);
	}
	if(start_out != NULL) *start_out = start;
	if(end_out != NULL) *end_out = end;
	if(r_out != NULL) *r_out = r;
	if(w_out != NULL) *w_out = w;
	if(x_out != NULL) *x_out = x;
	if(p_out != NULL) *p_out = p;
	if(offset_out != NULL) *offset_out = offset;
	if(major_out != NULL) *major_out = major;
	if(minor_out != NULL) *minor_out = minor;
	if(inode_out != NULL) *inode_out = inode;
	return(1);
}

void close_maps(int fd)
{
	close(fd);
}

static int create_vm_file(unsigned long len)
{
	int fd;
	char zero;

	if((fd = open("vm_file", O_RDWR | O_CREAT | O_EXCL, 0777)) < 0){
		perror("open - cannot create ./vm_file");
		exit(1);
	}
	if(unlink("vm_file") < 0){
		perror("unlink");
		exit(1);
	}
	if(lseek(fd, len, SEEK_SET) < 0){
		perror("lseek");
		exit(1);
	}
	zero = 0;
	if(write(fd, &zero, 1) != 1){
		perror("write");
		exit(1);
	}
	return(fd);
}

void remap_data(void *segment_start, void *segment_end)
{
	void *addr;
	unsigned long start, end, size;
	int fd, data, prot;
	char r, w, x;

	fd = open_maps();
	while(read_map(fd, &start, &end, &r, &w, &x, NULL, NULL, NULL, NULL, 
		       NULL) != 0){
		if(((unsigned long) segment_start >= start) && 
		   ((unsigned long) segment_end <= end)){
			prot = 0;
			if(r == 'r') prot |= PROT_READ;
			if(w == 'w') prot |= PROT_WRITE;
			if(x == 'x') prot |= PROT_EXEC;
			size = (unsigned long) segment_end - (unsigned long) segment_start;
			data = create_vm_file(size);
			if((addr = mmap(NULL, size, PROT_WRITE | PROT_READ, MAP_SHARED, 
					data, 0)) < 0){
				perror("mapping new data segment");
				exit(1);
			}
			memcpy(addr, segment_start, size);
			if(munmap(segment_start, size) < 0){
				perror("unmapping old data segment");
				exit(1);
			}
			if(mmap(segment_start, size, prot, MAP_SHARED | MAP_FIXED,
				data, 0) != segment_start){
				perror("mapping new data segment");
				exit(1);
			}
			if(munmap(addr, size) < 0){
				perror("unmapping new data segment");
				exit(1);
			}
			close_maps(fd);
			return;
		}
	}
	fprintf(stderr, "remap_data couldn't find data segment\n");
	exit(1);
}

unsigned long get_brk(void)
{
	return((unsigned long) sbrk(0));
}

int file_size(char *file)
{
	struct stat buf;

	if(stat(file, &buf) == -1){
		printk("Couldn't stat \"%s\" : %s\n", file, strerror(errno));
		return(-1);
	}
	return(buf.st_size);
}

void stop(void)
{
	while(1) sleep(1000000);
}

int linux_wait(int pid, int *status, int flags)
{
	return(waitpid(pid, status, flags)); 
}

void stack_protections(unsigned long address, int len)
{
	mprotect((void *) address, len, PROT_READ | PROT_WRITE | PROT_EXEC);
}

static unsigned long physmem_start = 0x50000000 + NESTING * 0x10000000;

unsigned long setup_memory(unsigned long total_size, 
			   unsigned long physmem_size, int *fd_out,
			   int *inode_out)
{
	void *mem;
	struct stat buf;

	mem = mmap((void *) physmem_start, total_size, PROT_NONE, 
		   MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
	if(mem < 0){
		perror("Mapping all of memory");
		exit(1);
	}
	munmap(mem, total_size);
	*fd_out = create_vm_file(physmem_size);
	if(mmap(mem, physmem_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED,
		*fd_out, 0) != mem){
		perror("Mapping physical memory");
		exit(1);
	}
	if(fstat(*fd_out, &buf) < 0){
		perror("Stat-ing phymem_fd");
		exit(1);
	}
	*inode_out = buf.st_ino;
	return((unsigned long) mem);
}

void map(unsigned long virt, unsigned long phys, unsigned long len, int r,
	 int w, int x)
{
	int prot;

	prot = (r ? PROT_READ : 0) | (w ? PROT_WRITE : 0) | 
		(x ? PROT_EXEC : 0);
	if((phys < physmem) || (phys > high_physmem))
		panic("map : physmem out of range");
	phys -= physmem;
	if(mmap((void *) virt, len, prot, MAP_SHARED | MAP_FIXED, physmem_fd,
		phys) != (void *) virt){
		perror("Mapping a page");
		exit(1);
	}
}

void unmap(unsigned long address, unsigned long len)
{
	if(munmap((void *) address, len) < 0){
		printk("munmap of 0x%x(%d) failed - errno = %d\n", address,
		       len, errno);
	}
}

void protect(unsigned long addr, unsigned long len, int r, int w, int x)
{
	int prot;

	prot = (r ? PROT_READ : 0) | (w ? PROT_WRITE : 0) | 
		(x ? PROT_EXEC : 0);
	if(mprotect((void *) addr, len, prot) == -1){
		perror("Protecting a page");
		panic("protect failed");
	}
}

void wait_for_stop(int pid, int sig)
{
	int status, ret;

	while(1){
		if(((ret = linux_wait(pid, &status, WUNTRACED)) < 0) ||
		   !WIFSTOPPED(status) || (WSTOPSIG(status) != sig)){
			if(ret < 0) printk("wait failed, errno = %d\n", errno);
			else if(WIFEXITED(status)) 
				printk("process exited with status %d\n", 
				       WEXITSTATUS(status));
			else if(WIFSIGNALED(status))
				printk("process exited with signal %d\n", 
				       WTERMSIG(status));
			else if((WSTOPSIG(status) == SIGVTALRM) ||
				(WSTOPSIG(status) == SIGIO)){
				ptrace(PTRACE_CONT, pid, 0, WSTOPSIG(status));
				continue;
			}
			else printk("process stopped with signal %d\n", 
				    WSTOPSIG(status));
			panic("wait_for_stop failed to wait for %d to stop "
			      "with %d\n", pid, sig);
		}
		return;
	}
}

static int aux_pids[16];
static int aux_pid_index = 0;

void register_pid(int pid)
{
	if(aux_pid_index == sizeof(aux_pids)/sizeof(aux_pids[0]))
		panic("Too many auxiliary pids");
	lock_pid();
	aux_pids[aux_pid_index++] = pid;
	unlock_pid();
}

void kill_aux_pids(void)
{
	int i;

	for(i=0;i<aux_pid_index;i++) kill_pid(aux_pids[i]);
	aux_pid_index = 0;
}

static int mem_blocked = 0;

void block_shlib_mem(void)
{
	if(mem_blocked || (NESTING > 0)) return;
	mem_blocked = 1;
	if(mmap((void *) 0x40000000, 0x20000000, PROT_NONE, 
		MAP_ANONYMOUS | MAP_FIXED | MAP_PRIVATE, -1, 
		0) != (void *) 0x40000000){
		printf("mmap failed in linux_main\n");
		exit(1);
	}
}

void unblock_shlib_mem(void)
{
	if(NESTING == 0){
		mem_blocked = 0;
		munmap((void *) 0x40000000, 0x20000000);
	}
}

int clone_and_wait(int (*fn)(void *), void *arg, void *sp, int flags)
{
	int pid;

	pid = clone(fn, sp, flags, arg);
	wait_for_stop(pid, SIGSTOP);
	return(pid);
}

int getmaster(char *line, int raw)
{
        struct termios tt;
	struct stat stb;
	char *pty, *bank, *cp;
	int master;

	pty = &line[strlen("/dev/ptyp")];
	for (bank = "pqrs"; *bank; bank++) {
		line[strlen("/dev/pty")] = *bank;
		*pty = '0';
		if (stat(line, &stb) < 0)
			break;
		for (cp = "0123456789abcdef"; *cp; cp++) {
			*pty = *cp;
			master = open(line, O_RDWR);
			if (master >= 0) {
				char *tp = &line[strlen("/dev/")];
				int ok;

				/* verify slave side is usable */
				*tp = 't';
				ok = access(line, R_OK|W_OK) == 0;
				*tp = 'p';
				if (ok) {
					if(raw){
						tcgetattr(master, &tt);
						cfmakeraw(&tt);
						tcsetattr(master, TCSADRAIN, 
							  &tt);
					}
					return(master);
				}
				(void) close(master);
			}
		}
	}
	panic("Out of pty's in getmaster");
	return(-1);
}

int get_pty(void)
{
	int fd;

	if((fd = open("/dev/ptmx", O_RDWR)) < 0){
		printk("get_pty : Couldn't open /dev/ptmx - errno = %d\n",
		       errno);
		return(-1);
	}
	if(grantpt(fd) < 0){
		printk("get_ptr : Couldn't grant pty - errno = %d\n", errno);
		return(-1);
	}
	if(unlockpt(fd) < 0){
		printk("get_ptr : Couldn't unlock pty - errno = %d\n", errno);
		return(-1);
	}
	return(fd);
}

void raw(int fd)
{
	struct termios tt;

	tcgetattr(fd, &tt);
	cfmakeraw(&tt);
	if(tcsetattr(fd, TCSADRAIN, &tt) < 0)
		printk("tcsetattr failed, errno = %d\n", errno);
}

void __wrap___strtold_internal(void)
{
	panic("__wrap___strtold_internal");
}

void __wrap___mktime_internal(void)
{
	panic("__wrap___mktime_internal");
}

void __wrap__IO_vfprintf(void)
{
	panic("__wrap__IO_vfprintf");
}

void __wrap___printf_fp(void)
{
	panic("__wrap___printf_fp");
}

void __wrap___printf_fphex(void)
{
	panic("__wrap___printf_fphex");
}
#ifdef notdef
void __wrap__IO_vfscanf(void)
{
	panic("__wrap__IO_vfscanf");
}
#endif
void __wrap_isinfl(void)
{
	panic("__wrap_isinfl");
}

void __wrap___isnanl(void)
{
	panic("__wrap___isnanl");
}

void __wrap___strtof_internal(void)
{
	panic("__wrap___strtof_internal");
}

void __wrap___strtod_internal(void)
{
	panic("__wrap___strtod_internal");
}

void __wrap___mpn_extract_long_double(void)
{
	panic("__wrap___mpn_extract_long_double");
}

void __wrap___mpn_construct_double(void)
{
	panic("__wrap___mpn_construct_double");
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

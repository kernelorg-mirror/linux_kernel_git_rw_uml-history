/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __USER_UTIL_H__
#define __USER_UTIL_H__

#include "sysdep/ptrace.h"

extern int grantpt(int __fd);
extern int unlockpt(int __fd);
extern char *ptsname(int __fd);

#define LONG_LEN (8)
#define PERM_LEN (4)
#define DEV_LEN (2)
#define LONG_DEC_LEN (10)
#define SIG_LEN (2)

#ifndef	_UNISTD_H
extern int write(int, const char *, int);
#endif

#define y(s) #s
#define yy(s) y(s)

#define PROC_UNTESTED() \
  do { char buf[100]; \
       static int stop_here = 1; \
       if(stop_here){ \
         sprintf(buf, "Untested (%d) [0x%p]: " __FILE__ " line " yy(__LINE__) \
		 "\n", getpid(), &stop_here); \
         write(1, buf, strlen(buf)); \
         stop(); \
      } \
  } while(0)

struct input_info {
	enum { INPUT_REBOOT, INPUT_HALT, INPUT_NEW_FD, INPUT_FORGET_FD, INPUT_CB, 
	       INPUT_ENABLE_FD } op;
	union {
		struct {
			int fd;
			void (*proc)(int);
		} new_fd;
		struct {
			void (*proc)(void *);
			int size;
			char data[128];
		} cb;
		int fd;
	} u;
};

enum { OP_NONE, OP_EXEC, OP_SWITCH, OP_THREAD, OP_FORK, OP_FORK_FINISH,
       OP_TRACE_ON, OP_TRACE_OFF };

struct init_thread {
	int (*proc)(void *);
	void *sp;
};

struct cpu_task {
	int pid;
	void *task;
};

struct reg_fd {
	int fd;
	void (*proc)(int);
};

extern struct reg_fd reg_fd[];

extern struct cpu_task cpu_tasks[];

extern int physmem_fd;

extern unsigned long low_physmem;
extern unsigned long high_physmem;
extern unsigned long physmem;
extern unsigned long end_vm;
extern unsigned long start_vm;

extern int physmem_inode;

extern int open_maps(void);
extern int read_map(int fd, unsigned long *start_out, unsigned long *end_out,
		    char *r_out, char *w_out, char *x_out, char *p_out, 
		    unsigned long *offset_out, unsigned long *major_out, 
		    unsigned long *minor_out, unsigned int *inode_out);
extern void close_maps(int fd);
extern unsigned long get_brk(void);
extern int file_size(char *file);
extern void stop(void);
extern int proc_start_thread(unsigned long ip, unsigned long sp);
extern void child_handler(int sig);
extern int linux_wait(int pid, int *status, int flags);
extern void stack_protections(unsigned long address, int len);
extern void abandon_proc_space(int (*proc)(void *), unsigned long sp);
extern int signals(void *unused);
extern unsigned long setup_memory(unsigned long total_size,
				  unsigned long physmem_size, int *fd_out,
				  int *inode_out);
extern void map(unsigned long virt, unsigned long phys, unsigned long len, 
		int r, int w, int x);
extern void unmap(unsigned long address, unsigned long len);
extern void protect(unsigned long addr, unsigned long len, int r, int w, 
		    int x);
extern void stop_pid(int pid);
extern void kill_pid(int pid);
extern void trap_pid(int pid);
extern void usr1_pid(int pid);
extern void cont_pid(int pid);
extern int __personality(int);
extern void signal_handler(void *task, unsigned long handler, int sig);
extern void syscall_handler(int unused);
extern int have_syscall_result(void *t, long *result_out, int *again_out);
extern void do_syscall(void *task, int pid);
extern void wait_for_stop(int pid, int sig, int tracing);
extern void *add_signal_handler(int sig, void (*handler)(int));
extern void signal_init(void);
extern void start_syscall_thread(void);
extern void finish_exec(int pid, unsigned long ip, unsigned long sp);
extern int start_fork_tramp(struct sys_pt_regs *saved_regs, 
			    unsigned long sig_stack, unsigned long temp_stack);
extern void register_pid(int pid, int is_main);
extern void kill_aux_pids(void);
extern void trace_myself(void);
extern void block_shlib_mem(void);
extern void unblock_shlib_mem(void);
extern void get_profile_timer(void);
extern void set_timers(void);
extern int clone_and_wait(int (*fn)(void *), void *arg, void *sp, int flags);
extern int get_main_pid(void);
extern int input_loop(void);
extern void usr1_and_wait(int pid);
extern void set_handler(int sig, void (*handler)(int), int flags, ...);
extern void set_sigstack(void *stack);
extern void (*set_signal_handler(int sig, void (*new_handler)(int)))(int);
extern void continue_execing_proc(int pid);
extern int linux_main(int argc, char **argv);
extern void remap_data(void *segment_start, void *segment_end);
extern int getmaster(char *line);
extern void set_cmdline(char *cmd);
extern void continue_fork(void *task, int pid, struct sys_pt_regs *regs);
extern void enable_fd(int fd);
extern void input_op(int op);
extern void input_new_fd(void (*proc)(int), int fd);
extern void input_cb(void (*proc)(void *), void *arg, int arg_len);
extern void input_forget_fd(int fd);
extern void setup_input(void);
extern int exit_kernel(int pid, void *task, int *signal_out);
extern void start_syscall(void *task, int pid);
extern int alt_stack_handler(void *arg);
extern void setup_altstack(unsigned long stack, int stack_size);
extern void process_stack_handler(int sig);
extern int get_pty(void);
extern void save_signal_state(int *sig_ptr);
extern void change_sig(int signal, int on);
extern void segv_handler(int sig);
extern void fill_in_regs(struct sys_pt_regs *regs, void *sc);
extern void fill_in_sigcontext(void *sc, struct sys_pt_regs *regs,
			       unsigned long cr2, int err);
extern int activate_fd(int irq, int fd, void *dev_id);
extern void reactivate_fd(int fd);
extern void free_irq_fd(void *dev_id);
extern void forward_interrupts(int pid);
extern void init_irq_signals(int on_sigstack);
extern void *um_kmalloc(int size);
#endif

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

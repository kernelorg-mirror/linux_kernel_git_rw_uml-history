#ifndef __KERN_UTIL_H__
#define __KERN_UTIL_H__

#define x(s) #s
#define xx(s) x(s)

#ifndef	_UNISTD_H
extern int write(int, const char *, int);
#endif

#define KERN_UNTESTED() \
  do { char buf[100]; \
       static int stop_here = 1; \
       if(stop_here){ \
         sprintf(buf, "Untested (%d) [0x%p]: " __FILE__ " line " xx(__LINE__) \
                 "\n", linux_getpid(), &stop_here); \
         write(1, buf, strlen(buf)); \
         stop(); \
       } \
  } while(0)

extern int starting_exec;

extern int kernel_fork(unsigned long flags, int (*fn)(void *), void * arg);
extern unsigned long stack_sp(unsigned long page);
extern int kernel_thread_proc(void *data);
extern int execute_syscall(int syscall, unsigned long *args);
extern void syscall_segv(int sig);
extern int current_pid(void);
extern void do_bh(void);
extern void set_extern_pid(int task_pid, int pid);
extern unsigned long alloc_new_stack(void);
extern int do_signal(int *error, int *signalled);
extern int current_external_pid(void);
extern void store_syscall(int syscall, unsigned long arg1, unsigned long arg2,
			  unsigned long arg3, unsigned long arg4, 
			  unsigned long arg5);
extern int current_syscall(unsigned long *args_out);
extern int is_stack_fault(unsigned long sp);
extern void segv(unsigned long address, int is_write);
extern int set_user_thread(int on);
extern void syscall_ready(void);
extern void set_syscall_result(int result, int for_real);
extern void set_tracing(int tracing);
extern int is_tracing(void);
extern int get_want_tracing(void);
extern int segv_syscall(void);
extern void ret_from_sys_call(void);
extern void add_perm_vma(unsigned long start, unsigned long end, char rperm,
			 char wperm, char xperm, char private, 
			 unsigned long offset);
extern void kern_finish_exec(unsigned long ip, unsigned long sp, int pid);
extern unsigned long *fork_regs(void);
extern int page_size(void);
extern int need_finish_fork(void);
extern int do_proc_op(int pid);
extern void free_stack(unsigned long stack);
extern void add_input_request(int op, int fd, void (*proc)(int));
extern int get_input_request(int *fd_out, void (**proc_out)(int), 
			     int *pid_out);
extern char *current_comm(void);
extern void signal_deliverer(int sig);
extern int sys_execve(char *file, char **argv, char **env);
extern unsigned long current_sigstack(void);
extern int temp_syscall_result(void);
extern void set_forced_fault(unsigned long addr);
extern unsigned long forced_fault(void);
extern char *current_cmd(void);
extern void timer_handler(int signal);
extern int sigs_blocked(void);
extern int set_signals(int on);
void block_signals(void);
void unblock_signals(void);
void force_sigbus(void);
#endif

#ifndef __PROC_ARCH_H__
#define __PROC_ARCH_H__

#define ERROR(string) write(2, string, strlen(string))

#define MESSAGE(string) write(1, string, strlen(string))

#define LINE(line) #line

#define UNTESTED() stop("Untested : " __FILE__ LINE(__LINE__))

#define UNDEFINED_BODY(func) \
  ERROR("Undefined proc " func " called\n"); \
  while(1)

#define UNDEFINED(func) void func(void) \
{ \
  UNDEFINED_BODY(#func); \
} 

extern void ret_from_sys_call(void);
#endif

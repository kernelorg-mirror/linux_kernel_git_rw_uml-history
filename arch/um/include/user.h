#ifndef __USER_H__
#define __USER_H__

extern void panic(char *fmt, ...);
extern int printk(char *fmt, ...);
extern void schedule(void);

#endif

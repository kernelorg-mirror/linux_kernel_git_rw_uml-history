#ifndef __SSL_H__
#define __SSL_H__

extern int getmaster(char *line);
extern void ssl_add_fd(int fd);
extern int ssl_thread(unsigned long stack);
extern void ssl_receive_char(int fd, char ch);

#endif

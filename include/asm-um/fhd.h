#ifndef __FAKE_UTIL_H__
#define __FAKE_UTIL_H__

extern int fake_fs_size(int fd);
extern int open_fake_fs(char *file);
extern int lseek_fake_fs(int fd, int offset);
extern int read_fake_fs(int fd, char *buffer, int len);

#endif

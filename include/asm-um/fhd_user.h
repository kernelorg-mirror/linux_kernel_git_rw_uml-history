#ifndef __UM_FHD_USER_H
#define __UM_FHD_USER_H

extern int fhd_fs_size(int fd);
extern int open_fhd_fs(char *file, int *openflags);
extern int lseek_fhd_fs(int fd, int offset);
extern int read_fhd_fs(int fd, char *buffer, int len);
extern int write_fhd_fs(int fd, char *buffer, int len);

#endif

#ifndef __UMN_H
#define __UMN_H

extern int open_umn_tty(int *orig_disc_out, int *slave_out, int *slipno_out);
extern void close_umn_tty(int master, int slave, int orig_disc);
extern int umn_send_packet(int fd, void *data, int len);
extern int set_umn_addr(int slipno, char *addr, char *ptp_addr);
extern void slip_unesc(unsigned char s);

#endif

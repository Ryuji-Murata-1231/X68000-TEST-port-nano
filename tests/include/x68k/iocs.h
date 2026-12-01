#ifndef NANO_TEST_IOCS_H
#define NANO_TEST_IOCS_H
struct iocs_fntbuf {short xl,yl;unsigned char buffer[72];};
int _iocs_romver(void);
int _iocs_tpalet2(int code,int color);
int _iocs_b_lpeek(const void *address);
int _iocs_b_locate(int x,int y);
void _iocs_b_curoff(void);
void _iocs_b_curon(void);
int _iocs_fntget(int size,int code,struct iocs_fntbuf *font);
void _iocs_txrascpy(int src_dst_packed,int count,int dir_planes);
#endif

/* Resident IOCS vector snapshot for the HIOCS installation check. */
#include <x68k/iocs.h>
#include <x68k/dos.h>
#include <stdio.h>

int main(void)
{
    static const unsigned calls[] = {0x0f,0x16,0x19,0x20,0x21,0x22,0x23,0x2f,0x94,0xb0,0xb5};
    unsigned i;
    FILE *log = fopen("A:/HIOVECT.LOG", "w");
    if (!log) return 1;
    printf("ROMVER=%08x\n", _iocs_romver());
    for (i=0;i<sizeof(calls)/sizeof(calls[0]);i++)
        printf("IOCS %02x = %08x\n", calls[i],
               (unsigned)_iocs_b_lpeek((void *)(0x400+calls[i]*4)));
    fprintf(log,"stdout IOCTRL=%08x; direct DOS WRITE=%d\n",
            _dos_ioctrlgt(1),_dos_write(1,"DOS WRITE test\r\n",16));
    fprintf(log,"ROMVER=%08x\n",_iocs_romver());
    for(i=0;i<sizeof(calls)/sizeof(calls[0]);i++)
        fprintf(log,"IOCS %02x = %08x\n",calls[i],
                (unsigned)_iocs_b_lpeek((void *)(0x400+calls[i]*4)));
    fprintf(log,"stdout fflush=%d\n",fflush(stdout));
    fclose(log);
    return 0;
}

/* Diagnostic helper: observe Human68k settings without modifying them. */
#include <x68k/dos.h>
#include <stdio.h>
int main(int argc,char **argv)
{
    int modes[6],i;FILE *out;
    if(argc!=2)return 2;
    modes[0]=_dos_breakck(-1);
    for(i=1;i<6;i++)modes[i]=_dos_breakck((i<<8)|255);
    out=fopen(argv[1],"wb");if(!out)return 3;
    for(i=0;i<6;i++)fprintf(out,"%d=%d\n",i,modes[i]);
    return fclose(out)?4:0;
}

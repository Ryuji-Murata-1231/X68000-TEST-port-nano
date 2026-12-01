/* Native Human68k verification helper: save the full current key table.
 * GPL-3.0-or-later.  Usage: FNKSNAP filename.bin */
#include <stdio.h>
#include <x68k/dos.h>

int main(int argc,char **argv)
{
    char definitions[712]={0};
    FILE *file;
    int failed;
    if(argc!=2)return 2;
    _dos_fnckeygt(0,definitions);
    file=fopen(argv[1],"wb");
    if(!file)return 1;
    failed=(fwrite(definitions,1,sizeof(definitions),file)!=sizeof(definitions));
    if(fclose(file))failed=1;
    return failed;
}

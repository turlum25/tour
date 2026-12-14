/* SPDX-License-Identifier: MIT */
#include "kernel.h"
#include "net/curl_port/file_output.h"
#include "drivers/disk/ext4/include/ext4.h"

extern uint8_t sata_mounted, nvme_mounted;
struct tour_file_output {
    ext4_file file;
    char final[256], part[256];
    const char *mount;
};

static int valid_path(const char *p)
{
    if(!p || strlen(p)>240) return 0;
    if(strncmp(p,"/sata/",6) && strncmp(p,"/nvme/",6)) return 0;
    p+=6;
    for(;;) {
        const char *start=p;
        while(*p && *p!='/') {
            if((unsigned char)*p<33 || (unsigned char)*p>126 || *p=='\\') return 0;
            ++p;
        }
        size_t n=p-start;
        if(!n || (n==1 && *start=='.') || (n==2 && start[0]=='.' && start[1]=='.')) return 0;
        if(!*p) return 1;
        ++p;
    }
}

struct tour_file_output *tour_file_begin(const char *path)
{
    if(!valid_path(path)) {print("Use an absolute /sata/ or /nvme/ file path (no spaces or dot segments)\n");return 0;}
    int sata=!strncmp(path,"/sata/",6);
    if(sata?!sata_mounted:!nvme_mounted) {print("Output disk is not mounted\n");return 0;}
    struct tour_file_output *out=malloc(sizeof(*out));
    if(!out) return 0;
    memset(out,0,sizeof(*out));
    out->mount=sata?"/sata/":"/nvme/";
    strcpy(out->final,path); strcpy(out->part,path);
    strcpy(out->part+strlen(path),".part");
    char parent[256]; strcpy(parent,path);
    size_t i=strlen(parent); while(i && parent[i-1]!='/') --i;
    parent[i]=0;
    if(ext4_inode_exist(parent,EXT4_DE_DIR)!=EOK ||
       ext4_inode_exist(out->final,EXT4_DE_UNKNOWN)!=ENOENT ||
       ext4_inode_exist(out->part,EXT4_DE_UNKNOWN)!=ENOENT) {
        print("Output or .part already exists, or parent directory is unavailable\n");free(out);return 0;
    }
    // dont overwrite someones shit just to download a file
    if(ext4_fopen2(&out->file,out->part,O_CREAT|O_WRONLY)!=EOK) {
        print("Could not create output .part file\n");free(out);return 0;
    }
    if(ext4_fsize(&out->file)!=0) {
        ext4_fclose(&out->file);free(out);print("Output changed while opening\n");return 0;
    }
    return out;
}

int tour_file_write(struct tour_file_output *out,const void *data,size_t size)
{
    size_t written=0;
    return ext4_fwrite(&out->file,data,size,&written)==EOK && written==size;
}

int tour_file_finish(struct tour_file_output *out,int complete)
{
    if(!out) return 0;
    int ok=ext4_fclose(&out->file)==EOK;
    if(ext4_cache_flush(out->mount)!=EOK) ok=0;
    if(ok && complete && ext4_inode_exist(out->final,EXT4_DE_UNKNOWN)==ENOENT &&
       ext4_frename(out->part,out->final)==EOK) {
        ok=ext4_cache_flush(out->mount)==EOK;
        print(ok?"Saved: ":"File renamed but disk flush failed: ");print(out->final);print("\n");
    } else {
        ok=0;print("Download not completed; partial file: ");print(out->part);print("\n");
    }
    free(out);return ok;
}

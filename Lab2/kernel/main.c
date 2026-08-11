#include <stdint.h>
#include <stddef.h>
#define FDT_BEGIN_NODE 0x00000001
#define FDT_END_NODE   0x00000002
#define FDT_PROP       0x00000003
#define FDT_NOP        0x00000004
#define FDT_END        0x00000009


static unsigned long g_uart_base = 0x10000000UL;  // 取代原本的 #define UART_BASE
static unsigned long g_initrd=0x88200000UL;
static unsigned long g_initrd_end ;
static unsigned long g_initrd_len ;
#define UART_RBR  (unsigned char*)(g_uart_base + 0x0)
#define UART_THR  (unsigned char*)(g_uart_base + 0x0)
#define UART_LSR  (unsigned char*)(g_uart_base + 0x5)

#define LSR_DR    (1 << 0)
#define LSR_TDRQ  (1 << 5)
#define SBI_EXT_BASE 0x10
static unsigned long g_hartid;
static void* g_dtb;
struct cpio_t {
    char magic[6];
    char ino[8];
    char mode[8];
    char uid[8];
    char gid[8];
    char nlink[8];
    char mtime[8];
    char filesize[8];
    char devmajor[8];
    char devminor[8];
    char rdevmajor[8];
    char rdevminor[8];
    char namesize[8];
    char check[8];
};

static inline uint32_t bswap32(uint32_t x) {
    return ((x & 0x000000FFU) << 24) |
           ((x & 0x0000FF00U) << 8)  |
           ((x & 0x00FF0000U) >> 8)  |
           ((x & 0xFF000000U) >> 24);
}

static inline uint64_t bswap64(uint64_t x) {
    return ((x & 0x00000000000000FFULL) << 56) |
           ((x & 0x000000000000FF00ULL) << 40) |
           ((x & 0x0000000000FF0000ULL) << 24) |
           ((x & 0x00000000FF000000ULL) << 8)  |
           ((x & 0x000000FF00000000ULL) >> 8)  |
           ((x & 0x0000FF0000000000ULL) >> 24) |
           ((x & 0x00FF000000000000ULL) >> 40) |
           ((x & 0xFF00000000000000ULL) >> 56);
}

static inline const void* align_up(const void* ptr, size_t align) {
    return (const void*)(((uintptr_t)ptr + align - 1) & ~(align - 1));
}
int mystrlen(const char* s){
    int num = 0;
    while(*s!='\0'){
        num++;
        s++;
    }
    return num;
}
char* mystrchr(char* s,char c){
        while(*s!='\0'){
            if(*s == c){
                return s;
            }
            s++;
        }
        return 0;
}
int mystrncmp(const char* a, char* b, int n) {
    for (int i = 0; i < n; i++) {
        if (*a != *b) {
            return 0;
        }
        a++;
        b++;
    }
    return 1;
}
int split(const char* path, char* start[16] , int len[16], char a){
    if(*path == a){
        path++;
    }
    char* temp = path;
    int count = 0;
    int i=0;
    
    while(1){
        if(*temp == a){
            len[i]=count;
            start[i]=path;
            i++;
            count=0;
            path = ++temp;
            continue;
        }
        else if(*temp == '\0'){
            len[i]=count;
            start[i]=path;
            break;
        }
        count++;
        temp++;

    }
    return i+1;
}
struct fdt_header {
    uint32_t magic;
    uint32_t totalsize;
    uint32_t off_dt_struct;
    uint32_t off_dt_strings;
    uint32_t off_mem_rsvmap;
    uint32_t version;
    uint32_t last_comp_version;
    uint32_t boot_cpuid_phys;
    uint32_t size_dt_strings;
    uint32_t size_dt_struct;
};


static int hextoi(const char* s, int n) {
    int r = 0;
    while (n-- > 0) {
        r = r << 4;
        if (*s >= '0' && *s <= '9')
            r += *s++ - '0';
        else if (*s >= 'a' && *s <= 'f')
            r += *s++ - 'a' + 10;
        else if (*s >= 'A' && *s <= 'F')
            r += *s++ - 'A' + 10;
        else
            s++;
    }
    return r;
}
enum sbi_ext_base_fid {
    SBI_EXT_BASE_GET_SPEC_VERSION = 0,  // SBI 規格版本
    SBI_EXT_BASE_GET_IMP_ID      = 1,  // 實作 ID（OpenSBI = 1）
    SBI_EXT_BASE_GET_IMP_VERSION = 2,  // 實作版本號
    SBI_EXT_BASE_PROBE_EXT       = 3,  // 查某個 extension 是否支援
};

struct sbiret {
    long error;
    long value;
};
static int align(int n, int byte) {
    return (n + byte - 1) & ~(byte - 1);
}

struct sbiret sbi_ecall(int ext, int fid,
                        unsigned long arg0, unsigned long arg1,
                        unsigned long arg2, unsigned long arg3,
                        unsigned long arg4, unsigned long arg5) {
    struct sbiret ret;
    register unsigned long a0 asm("a0") = arg0;
    register unsigned long a1 asm("a1") = arg1;
    register unsigned long a2 asm("a2") = arg2;
    register unsigned long a3 asm("a3") = arg3;
    register unsigned long a4 asm("a4") = arg4;
    register unsigned long a5 asm("a5") = arg5;
    register unsigned long a6 asm("a6") = (unsigned long)fid;
    register unsigned long a7 asm("a7") = (unsigned long)ext;
    asm volatile("ecall"
                 : "+r"(a0), "+r"(a1)
                 : "r"(a2), "r"(a3), "r"(a4), "r"(a5), "r"(a6), "r"(a7)
                 : "memory");
    ret.error = a0;
    ret.value = a1;
    return ret;
}
long sbi_get_spec_version(void) {
    struct sbiret ret = sbi_ecall(SBI_EXT_BASE, SBI_EXT_BASE_GET_SPEC_VERSION,
                                  0, 0, 0, 0, 0, 0);
    return ret.value;
}

long sbi_get_impl_id(void) {
    struct sbiret ret = sbi_ecall(SBI_EXT_BASE, SBI_EXT_BASE_GET_IMP_ID,
                                  0, 0, 0, 0, 0, 0);
    return ret.value;
}

long sbi_get_impl_version(void) {
    struct sbiret ret = sbi_ecall(SBI_EXT_BASE, SBI_EXT_BASE_GET_IMP_VERSION,
                                  0, 0, 0, 0, 0, 0);
    return ret.value;
}
int mystrcmp(const char *a,const char *b){
    while(*a && *b){
        if(*a!=*b){
            return 0;
        }
        a++;
        b++;
    }
    return *a==*b;
}
char uart_getc() {
    // TODO: Implement this function
    while((*UART_LSR & LSR_DR)==0){
        
    }
    return *UART_RBR;
}

void uart_putc(char c) {
    // TODO: Implement this function
    while((*UART_LSR & LSR_TDRQ)==0){
        
    }
    *UART_THR = c;
}

void uart_puts(const char* s) {
    while(1){
        if(*s=='\0'){
            break;
        }
        else{
            uart_putc(*s);
            s++;
        }
    }
    
    // TODO: Implement this function
}

void uart_hex(unsigned long h) {
    uart_puts("0x");
    for (int i = 60; i >= 0; i -= 4) {
        int digit = (h >> i) & 0xF;
        if (digit < 10)
            uart_putc('0' + digit);
        else
            uart_putc('a' + digit - 10);
    }
}
int fdt_path_offset(const void* fdt, const char* path) {
    const struct fdt_header* hdr = (const struct fdt_header*)fdt; // 把fdt這個沒有定義的結構丟到fdt_header中使用
    uart_hex(bswap32(hdr->magic));
    uart_puts("\r\n");
    if (bswap32(hdr->magic) != 0xd00dfeed) return -1; //檢查fdt的header裡面的開頭是不是對的
    const char* struct_start = (const char*)fdt + bswap32(hdr->off_dt_struct);
    const char* p = struct_start;  
    // TODO: Implement this function
    // 拆路徑
    char* start[16];
    int  len[16];
    int num_components = split(path,start,len,'/');
    //strncpy(path_copy, path, sizeof(path_copy));
    
    /*
    char* components[16];
    int num_components = 0;
    char* seg = strtok(path_copy, "/");
    while (seg && num_components < 16) {
        components[num_components++] = seg;
        seg = strtok(NULL, "/");
    }
    */
    
    int depth = -1;    // 目前在樹的第幾層
    int matched = 0;  // 已經配對到路徑的第幾段
    while (1) {
        uint32_t tok = bswap32(*(const uint32_t*)p);
        int node_offset = (int)((p) - struct_start);  // 記住這個 token 的位置
        p += 4;

        if (tok == FDT_BEGIN_NODE) {
            const char* name = p;
            
            size_t name_len = mystrlen(name);
            p = (const char*)align_up(p + name_len + 1, 4);
            int query_has_at = 0;
            for (int k = 0; k < len[matched]; k++) {
            if (start[matched][k] == '@') {
                query_has_at = 1;
                break;
                }
            }
            // 如果目前層數 == 已配對數，代表可以試著配對下一段
            const char* at = mystrchr(name, '@');
            size_t cmp_len;
            if(query_has_at==1){
                cmp_len = mystrlen(name);

            }
            else{
                cmp_len = at ? (size_t)(at - name) : mystrlen(name);
            }
            if (mystrncmp(name, start[matched], cmp_len) == 1 
                && len[matched] == cmp_len) {
                
                    matched++;
                    if (matched == num_components)
                        return node_offset;  // 全部配對完，找到了！
                
            }
            depth++;

        } else if (tok == FDT_END_NODE) {
            depth--;
            if (depth < matched) matched = depth;  // 退出時要回退 matched

        } else if (tok == FDT_PROP) {
            uint32_t prop_len = bswap32(*(const uint32_t*)p); p += 4;
            p += 4;  // 跳過 nameoff
            p = (const char*)align_up(p + prop_len, 4);

        } else if (tok == FDT_END) {
            return -1;  // 找不到
        }
    }
    
}

const void* fdt_getprop(const void* fdt, int nodeoffset, const char* name, int* lenp) {
    const struct fdt_header* hdr = (const struct fdt_header*)fdt;
    const char* struct_start = (const char*)fdt + bswap32(hdr->off_dt_struct);
    const char* strings      = (const char*)fdt + bswap32(hdr->off_dt_strings);

    const char* p = struct_start + nodeoffset;

    p += 4;  // 跳過 FDT_BEGIN_NODE token
    size_t nlen = mystrlen(p);  // 跳過節點名稱字串
    p = (const char*)align_up(p + nlen + 1, 4);

    while (1) {
        uint32_t tok = bswap32(*(const uint32_t*)p);
        p += 4;

        if (tok == FDT_PROP) {
            uint32_t prop_len = bswap32(*(const uint32_t*)p); p += 4;
            uint32_t nameoff  = bswap32(*(const uint32_t*)p); p += 4;
            const char* prop_name = strings + nameoff;
            const void* data = p;
            p = (const char*)align_up(p + prop_len, 4);

            if (mystrcmp(prop_name, name) != 0) {
                if (lenp) *lenp = (int)prop_len;
                return data;
            }
        } else if (tok == FDT_NOP) {
            // 跳過
        } else {
            return NULL;
        }
    }
}

void initrd_list(const void* rd) {
    // TODO: Implement this function
    const char* p = (const char*)rd;
    
    while (1) {
        const struct cpio_t* hdr = (const struct cpio_t*)p;
        //printf("magic: %.6s\n", hdr->magic);  // 加這行
        // 確認 magic
        if (mystrncmp(hdr->magic, "070701", 6) != 1) break;

        int namesize = hextoi(hdr->namesize, 8);
        int filesize = hextoi(hdr->filesize, 8);

        // 檔名在 header 後面
        const char* filename = p + sizeof(struct cpio_t);

        // 遇到結束標記就停
        if (mystrcmp(filename, "TRAILER!!!") == 1) break;

        // 印出檔名和大小（跳過 "." 這個目錄）
        if (mystrcmp(filename, ".") != 1)
        {
            uart_puts(filename);
            uart_puts("\r\n");
            uart_hex(filesize);
            uart_puts("\r\n");
        }
            

        // 跳到下一個 entry
        int header_and_name = sizeof(struct cpio_t) + namesize;
        p += align(header_and_name, 4);  // header + name，對齊 4
        p += align(filesize, 4);          // file data，對齊 4
    }
}
void initrd_cat(const void* rd, const char* filename1) {
    const char* p = (const char*)rd;
    
    while (1) {
        const struct cpio_t* hdr = (const struct cpio_t*)p;
        //printf("magic: %.6s\n", hdr->magic);  // 加這行
        // 確認 magic
        if (mystrncmp(hdr->magic, "070701", 6) != 1) break;

        int namesize = hextoi(hdr->namesize, 8);
        
        int filesize = hextoi(hdr->filesize, 8);

        // 檔名在 header 後面
        const char* filename = p + sizeof(struct cpio_t);
        
        // 遇到結束標記就停
        if (mystrcmp(filename, "TRAILER!!!") == 1) break;

        // 印出檔名和大小（跳過 "." 這個目錄）
        if (mystrcmp(filename, ".") == 1)
        {
            
        }
        else if(mystrcmp(filename, filename1) == 1){
            int header_and_name = sizeof(struct cpio_t) + namesize;
            p += align(header_and_name, 4);  // header + name，對齊 4
            for(int i=0;i<filesize;i++){
                uart_putc(*p);
                p++;
            }
            uart_puts("\r\n");
            break;

        }
            

        // 跳到下一個 entry
        int header_and_name = sizeof(struct cpio_t) + namesize;
        p += align(header_and_name, 4);  // header + name，對齊 4
        p += align(filesize, 4);          // file data，對齊 4
    }

}
void start_kernel(unsigned long hartid, void* dtb) {
    //uart_hex((unsigned long)dtb);
    //uart_puts("\r\n");
    int off = fdt_path_offset(dtb, "/soc/serial");
    //uart_hex((unsigned long)(int)off);
    //uart_puts("\r\n");
    if(off!=-1){
        uart_puts("soc/serial found\r\n");
        int prop_len;
        const void* prop = fdt_getprop(dtb, off, "reg", &prop_len);
        if(prop != NULL){
        const uint64_t* reg = (const uint64_t*)prop;
        g_uart_base = bswap64(reg[0]);
        }
    }
    else{
        uart_puts("soc/serial NOT found\r\n");
    }
    
    
    g_hartid = hartid;
    g_dtb = dtb;
    uart_puts("\nStarting kernel ...\r\n");
    //uart_hex(g_uart_base);
    char buf[128];
    int index =0 ;

    off = fdt_path_offset(dtb, "/chosen");
    if (off != -1) {
        uart_puts("chosen found\r\n");
        int prop_len;
        const void* prop = fdt_getprop(dtb, off, "linux,initrd-start", &prop_len);
        const void* prop1 = fdt_getprop(dtb, off, "linux,initrd-end" , &prop_len);
        
        if(prop != NULL){
        const uint64_t* initrd = (const uint64_t*)prop;
        g_initrd = bswap64(initrd[0]);
        }
        if(prop1 != NULL){
        const uint64_t* initrd_end = (const uint64_t*)prop1;
        g_initrd_end = bswap64(initrd_end[0]);
        }
        g_initrd_len = g_initrd_end - g_initrd;

    }
    else{
        uart_puts("chosen NOT found\r\n");
    }
    /*uart_hex(g_initrd);
    uart_puts("\r\n");
    uart_hex(g_initrd_end);
    uart_puts("\r\n");
    */
    
    while (1) {
        
        char c = uart_getc();
        if(c=='\n' || c=='\r'){
            char* start[16];
            int  len[16];
            buf[index]='\0';
            split(buf,start,len,' ');
            if(mystrncmp(start[0],"cat",len[0])==1 && len[0]==3){
                    
                initrd_cat((void*)g_initrd,start[1]);
            }
            buf[index] = '\0';
            if(mystrcmp(buf,"help")){
                uart_puts("\r\n");
                uart_puts("help  - print all available commands\r\n");
                uart_puts("hello - print Hello World!");
            }
            if(mystrcmp(buf,"hello")){
                uart_puts("\r\n");
                uart_puts("Hello World!");
            }
            if (mystrcmp(buf, "info")) {
                uart_puts("\r\nSpec version:  "); uart_hex(sbi_get_spec_version());
                uart_puts("\r\nImpl ID:       "); uart_hex(sbi_get_impl_id());
                uart_puts("\r\nImpl version:  "); uart_hex(sbi_get_impl_version());
            }
            if(mystrcmp(buf,"ls")){
                uart_puts("\r\n");
                initrd_list((void*)g_initrd);
            }
            uart_puts("\r\n");
            index=0;
        }
        else{
            uart_putc(c);
            buf[index]=c;
            index++;
        }
        


    }
}

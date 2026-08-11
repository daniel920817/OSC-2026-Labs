#define UART_BASE 0x10000000UL
#define UART_RBR  (unsigned char*)(UART_BASE + 0x0)
#define UART_THR  (unsigned char*)(UART_BASE + 0x0)
#define UART_LSR  (unsigned char*)(UART_BASE + 0x5)
#define LSR_DR    (1 << 0)
#define LSR_TDRQ  (1 << 5)
#define SBI_EXT_BASE 0x10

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
int mystrcmp(char *a,char *b){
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

void start_kernel() {
    uart_puts("\nStarting kernel ...\n");
    char buf[128];
    int index =0 ;

    while (1) {
        
        char c = uart_getc();
        if(c=='\n' || c=='\r'){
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

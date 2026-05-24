// ============================================================================
// XG'den Tahsin tarafından yazılmıştır
// Xash3D için sahte sunucu 
// ============================================================================

#define _GNU_SOURCE
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>   // dns'i sıfırdan yazmamak için buna mecburuz sanırım
#include <pthread.h>

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned long long u64;

#define KERNEL_WRITE(fd, buf, count) syscall(SYS_write, fd, buf, count)

// soket makroları
#define INJECT_PACKET sendto
#define DRAIN_SOCKET  recvfrom
#define HOLY_BIND     bind

// libc ye veda
volatile int HOLY_SPINLOCK = 0;

static inline void lock_cpu_cache() {
    while (__sync_lock_test_and_set(&HOLY_SPINLOCK, 1)) {
        __asm__ volatile("pause" ::: "memory"); 
    }
}

static inline void unlock_cpu_cache() {
    __sync_lock_release(&HOLY_SPINLOCK);
}

// işlemcinin zaman damgası
static inline u32 divine_random() {
    u32 lo, hi;
    __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
    return (lo ^ hi) & 0x7FFFFFFF;
}

// küçük string libim :DDdddddddd
void holy_memcpy(u8* dest, const u8* src, u32 len) {
    while(len--) *dest++ = *src++;
}
u8* holy_strcpy(u8* dest, const char* src) {
    while(*src) *dest++ = *src++;
    return dest;
}
u8* cast_u32_to_string(u8* buf, u32 val) {
    if (val == 0) { *buf++ = '0'; return buf; }
    u8 temp[16]; int i = 0;
    while (val > 0) { temp[i++] = (val % 10) + '0'; val /= 10; }
    while (i > 0) { *buf++ = temp[--i]; }
    return buf;
}

// ekrana saf byte yazma fonksiyonu
void holy_print(const char* msg) {
    u32 len = 0;
    while(msg[len]) len++;
    KERNEL_WRITE(1, msg, len);
}

// ip Adresini konsola işleme
void log_network_event(u32 ip, u16 port, const char* prefix) {
    u8* bytes = (u8*)&ip;
    u8 buf[128];
    u8* cur = holy_strcpy(buf, prefix);
    cur = cast_u32_to_string(cur, bytes[0]); *cur++ = '.';
    cur = cast_u32_to_string(cur, bytes[1]); *cur++ = '.';
    cur = cast_u32_to_string(cur, bytes[2]); *cur++ = '.';
    cur = cast_u32_to_string(cur, bytes[3]); *cur++ = ':';
    cur = cast_u32_to_string(cur, ntohs(port)); *cur++ = '\n';
    *cur = 0;
    holy_print((char*)buf);
}

// DURUM YÖNETİMİ

struct __attribute__((packed)) HolyChallenge {
    u32 ip;
    u16 port;
    u32 challenge;
    u8  active;
};

struct HolyChallenge SHRINE[16];
u8 IS_BAPTIZED = 0; // master da mıyız?


// heartbeat
void* heartbeat_loop(void* arg) {
    int sock = *(int*)arg;
    const char* masters[] = {"mentality.rip", "ms2.mentality.rip", "ms3.mentality.rip"};
    
    while (1) {
        for (int i = 0; i < 3; i++) {
            struct hostent *he = gethostbyname(masters[i]);
            if (!he) continue;

            struct sockaddr_in m_addr;
            u8* p = (u8*)&m_addr; for(u32 j=0; j<sizeof(m_addr); j++) p[j] = 0;
            m_addr.sin_family = AF_INET;
            m_addr.sin_port = htons(27010);
            holy_memcpy((u8*)&m_addr.sin_addr, (u8*)he->h_addr_list[0], he->h_length);

            u32 challenge = divine_random();

            lock_cpu_cache();
            for (int j = 0; j < 16; j++) {
                if (!SHRINE[j].active || (SHRINE[j].ip == m_addr.sin_addr.s_addr && SHRINE[j].port == m_addr.sin_port)) {
                    SHRINE[j].ip = m_addr.sin_addr.s_addr;
                    SHRINE[j].port = m_addr.sin_port;
                    SHRINE[j].challenge = challenge;
                    SHRINE[j].active = 1;
                    break;
                }
            }
            unlock_cpu_cache();

            // burdan sonrası sıkıntı
            u8 payload[6];
            // 'q' (0x71) ve 0xFF
            *(u16*)payload = 0xFF71; 
            // 4 byte challenge doğrudan bellek ofsetine
            *(u32*)(payload + 2) = challenge; 

            INJECT_PACKET(sock, payload, 6, 0, (struct sockaddr *)&m_addr, sizeof(m_addr));
            log_network_event(m_addr.sin_addr.s_addr, m_addr.sin_port, "[>] heartbeat -> ");
        }
        sleep(60);
    }
    return NULL;
}

// main
int main() {
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    
    struct sockaddr_in server_addr;
    u8* s_ptr = (u8*)&server_addr;
    for(u32 i=0; i<sizeof(server_addr); i++) s_ptr[i] = 0;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = 0; // 0.0.0.0
    server_addr.sin_port = htons(27015);

    HOLY_BIND(sock, (struct sockaddr *)&server_addr, sizeof(server_addr));

    struct timeval tv;
    tv.tv_sec = 0; tv.tv_usec = 500000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    holy_print("[*] Fake Server By Tahsin: 0.0.0.0:27015\n");

    pthread_t hb_thread;
    pthread_create(&hb_thread, NULL, heartbeat_loop, &sock);

    u8 buf[4096];

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);

        int n = DRAIN_SOCKET(sock, buf, sizeof(buf), 0, (struct sockaddr *)&client_addr, &client_len);
        if (n <= 4) continue;
        
        // \xff\xff\xff\xff KONTROLÜ
        if (*(u32*)buf != 0xFFFFFFFF) continue;

        u8 *payload = buf + 4;
        u32 payload_len = n - 4;
        u32 c_ip = client_addr.sin_addr.s_addr;
        u16 c_port = client_addr.sin_port;

        // PROTOKOL DİSSEKSİYONU
        if (*payload == 0x73) { // 's' Master Challenge
            if (payload_len < 10) continue;
            
            // unaligned memory access
            u32 master_challenge = *(u32*)(payload + 2);
            u32 hb_challenge_echo = *(u32*)(payload + 6);

            u8 is_valid = 0;
            lock_cpu_cache();
            for (int i = 0; i < 16; i++) {
                if (SHRINE[i].active && SHRINE[i].ip == c_ip && SHRINE[i].port == c_port && SHRINE[i].challenge == hb_challenge_echo) {
                    is_valid = 1; break;
                }
            }
            unlock_cpu_cache();

            if (!is_valid) {
                log_network_event(c_ip, c_port, "!!!!!!!!!!!(Gecersiz Challenge): ");
                continue;
            }

            // infostring
            u8 packet[2048];
            u8* cur = packet;
            *cur++ = '0'; *cur++ = '\n'; // 0\n
            
            cur = holy_strcpy(cur, "\\protocol\\49\\challenge\\");
            cur = cast_u32_to_string(cur, master_challenge);
            cur = holy_strcpy(cur, "\\players\\0\\max\\32\\bots\\0\\gamedir\\valve\\map\\crossfire\\type\\d\\password\\0\\os\\w\\secure\\0\\lan\\0\\version\\0.21\\region\\255\\product\\valve\\nat\\0");

            INJECT_PACKET(sock, packet, cur - packet, 0, (struct sockaddr *)&client_addr, client_len);

            if (!IS_BAPTIZED) {
                IS_BAPTIZED = 1;
                log_network_event(c_ip, c_port, "[+] Baglanti Kuruldu: ");
            }

        } 
        // "info" -> little endian HEX: 0x6F666E69
        // "netinfo" -> neti -> HEX: 0x6974656E
        else if (*(u32*)payload == 0x6F666E69 || *(u32*)payload == 0x6974656E) { 
            log_network_event(c_ip, c_port, "[INFO] client query -> ");
            
            u8 packet[2048];
            u8* cur = packet;
            *(u32*)cur = 0xFFFFFFFF; cur += 4; // header
            *(u32*)cur = 0x6F666E69; cur += 4; // "info"
            *cur++ = '\n';
            cur = holy_strcpy(cur, "\\p\\49\\map\\crossfire\\dm\\1\\team\\0\\coop\\0\\numcl\\0\\maxcl\\32\\gamedir\\valve\\password\\1\\host\\test");
            
            INJECT_PACKET(sock, packet, cur - packet, 0, (struct sockaddr *)&client_addr, client_len);
        }
        // "ping" -> HEX: 0x676E6970
        else if (*(u32*)payload == 0x676E6970) {
            // \xFF\xFF\xFF\xFFack
            u8 ackbuf[7];
            *(u32*)ackbuf = 0xFFFFFFFF;
            ackbuf[4] = 'a'; ackbuf[5] = 'c'; ackbuf[6] = 'k';
            INJECT_PACKET(sock, ackbuf, 7, 0, (struct sockaddr *)&client_addr, client_len);
        }
        // "getc" -> HEX: 0x63746567  || "conn" -> HEX: 0x6E6E6F63
        else if (*(u32*)payload == 0x63746567 || *(u32*)payload == 0x6E6E6F63) {
            char err[] = "\xFF\xFF\xFF\xFF""errormsg\n^1took them for granted for living so long";
            INJECT_PACKET(sock, err, sizeof(err)-1, 0, (struct sockaddr *)&client_addr, client_len);
            char disc[] = "\xFF\xFF\xFF\xFF""disconnect\n";
            INJECT_PACKET(sock, disc, sizeof(disc)-1, 0, (struct sockaddr *)&client_addr, client_len);
        }
    }

    return 0;
}

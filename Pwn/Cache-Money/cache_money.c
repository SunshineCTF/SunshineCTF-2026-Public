#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_WALLETS 16
#define MIN_LEDGER 0x20
#define MAX_LEDGER 0x100

struct wallet
{
    char name[16];
    uint64_t balance;
    char *ledger;
    size_t ledger_size;
    int active;
};

struct wallet *wallets[MAX_WALLETS];

void banner(void)
{
    puts("============================================");
    puts("   $$$ CACHE MONEY Crypto Wallet Manager $$$");
    puts("       \"Your coins, our heap.\"");
    puts("============================================");
}

void menu(void)
{
    puts("\n--- MAIN MENU ---");
    puts("1) Open Wallet");
    puts("2) Deposit (write to ledger)");
    puts("3) Withdraw (read from ledger)");
    puts("4) Transfer");
    puts("5) Close Wallet");
    puts("6) List Wallets");
    puts("0) Exit");
    printf(">>> ");
}

int read_int(void)
{
    char buf[32];
    if (!fgets(buf, sizeof(buf), stdin))
        exit(0);
    return atoi(buf);
}

int pick_wallet(const char *prompt)
{
    printf("%s (0-%d): ", prompt, MAX_WALLETS - 1);
    int idx = read_int();
    if (idx < 0 || idx >= MAX_WALLETS)
    {
        puts("[!] Invalid wallet index.");
        return -1;
    }
    return idx;
}

void open_wallet(void)
{
    int idx = -1;
    for (int i = 0; i < MAX_WALLETS; i++)
    {
        if (wallets[i] == NULL)
        {
            idx = i;
            break;
        }
    }
    if (idx == -1)
    {
        puts("[!] All wallet slots are full. Close one first.");
        return;
    }

    struct wallet *w = malloc(sizeof(struct wallet));
    if (!w)
    {
        puts("[!] Out of memory.");
        return;
    }
    memset(w, 0, sizeof(struct wallet));

    printf("[+] Opening wallet in slot #%d\n", idx);
    printf("    Wallet name: ");
    if (!fgets(w->name, sizeof(w->name), stdin))
        exit(0);
    w->name[strcspn(w->name, "\n")] = '\0';

    printf("    Ledger size (0x%x - 0x%x): ", MIN_LEDGER, MAX_LEDGER);
    size_t sz = (size_t)read_int();
    if (sz < MIN_LEDGER || sz > MAX_LEDGER)
    {
        puts("[!] Size out of range. Defaulting to 0x80.");
        sz = 0x80;
    }
    w->ledger_size = sz;
    w->ledger = malloc(sz);
    if (!w->ledger)
    {
        free(w);
        puts("[!] Out of memory.");
        return;
    }
    memset(w->ledger, 0, sz);

    w->balance = 0;
    w->active = 1;
    wallets[idx] = w;

    printf("[+] Wallet \"%s\" opened (%zu-byte ledger).\n",
           w->name, w->ledger_size);
    puts("    Start depositing to build your fortune!");
}

void deposit(void)
{
    int idx = pick_wallet("Deposit into which wallet?");
    if (idx < 0)
        return;

    struct wallet *w = wallets[idx];
    if (!w || !w->active)
    {
        puts("[!] That wallet is not active.");
        return;
    }
    if (!w->ledger)
    {
        puts("[!] Wallet has no ledger. Something went wrong.");
        return;
    }

    printf("    Depositing into \"%s\" (ledger: %zu bytes)\n", w->name, w->ledger_size);
    printf("    Enter transaction data: ");

    ssize_t n = read(STDIN_FILENO, w->ledger, w->ledger_size);
    if (n > 0)
    {
        w->balance += (uint64_t)n;
        printf("[+] Deposited %zd bytes. New balance: %lu\n", n, w->balance);
    }
}

void withdraw(void)
{
    int idx = pick_wallet("Withdraw from which wallet?");
    if (idx < 0)
        return;

    struct wallet *w = wallets[idx];
    if (!w || !w->active)
    {
        puts("[!] That wallet is not active.");
        return;
    }
    if (!w->ledger)
    {
        puts("[!] Wallet has no ledger.");
        return;
    }

    printf("[+] Ledger contents for \"%s\" (%zu bytes):\n    ", w->name, w->ledger_size);
    write(STDOUT_FILENO, w->ledger, w->ledger_size);
    printf("\n[+] Current balance: %lu\n", w->balance);
}

void transfer(void)
{
    int src_idx = pick_wallet("Transfer FROM which wallet?");
    if (src_idx < 0)
        return;

    struct wallet *src = wallets[src_idx];
    if (!src || !src->active)
    {
        puts("[!] Source wallet is not active.");
        return;
    }
    if (!src->ledger)
    {
        puts("[!] Source wallet has no ledger to transfer.");
        return;
    }

    int dst_idx = pick_wallet("Transfer TO which wallet?");
    if (dst_idx < 0)
        return;

    struct wallet *dst = wallets[dst_idx];
    if (!dst || !dst->active)
    {
        puts("[!] Destination wallet is not active.");
        return;
    }

    printf("[*] Transferring ledger from \"%s\" to \"%s\"...\n", src->name, dst->name);

    free(src->ledger);
    dst->ledger = src->ledger;
    dst->ledger_size = src->ledger_size;
    dst->balance += src->balance;

    src->ledger = NULL;
    src->ledger_size = 0;
    src->balance = 0;
    src->active = 0;

    printf("[+] Transfer complete. \"%s\" closed. \"%s\" balance: %lu\n",
           src->name, dst->name, dst->balance);
    puts("    All assets have been consolidated. Smart money move!");
}

void close_wallet(void)
{
    int idx = pick_wallet("Close which wallet?");
    if (idx < 0)
        return;

    struct wallet *w = wallets[idx];
    if (!w)
    {
        puts("[!] No wallet in that slot.");
        return;
    }

    printf("[*] Closing wallet \"%s\"...\n", w->name);
    if (w->ledger)
        free(w->ledger);
    free(w);
    wallets[idx] = NULL;
    puts("[+] Wallet closed. Thanks for banking with CACHE MONEY!");
}

void list_wallets(void)
{
    puts("\n--- PORTFOLIO OVERVIEW ---");
    for (int i = 0; i < MAX_WALLETS; i++)
        if (wallets[i] && wallets[i]->active)
            printf("  [%d] \"%s\" | balance: %lu | ledger: %zu bytes\n",
                   i, wallets[i]->name, wallets[i]->balance,
                   wallets[i]->ledger_size);
        else if (wallets[i])
            printf("  [%d] (inactive)\n", i);
        else
            printf("  [%d] (empty)\n", i);
    puts("--------------------------");
}

int main(void)
{
    banner();

    while (1)
    {
        menu();
        int choice = read_int();
        switch (choice)
        {
            case 1:
                open_wallet();
                break;
            case 2:
                deposit();
                break;
            case 3:
                withdraw();
                break;
            case 4:
                transfer();
                break;
            case 5:
                close_wallet();
                break;
            case 6:
                list_wallets();
                break;
            case 0:
                puts("[*] Cashing out. See you on the blockchain!");
                exit(0);
            default:
                puts("[?] Invalid option. Are you even crypto-literate?");
                break;
        }
    }

    return 0;
}

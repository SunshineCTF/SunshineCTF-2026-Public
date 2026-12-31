#include <stdio.h>

#define ROUNDS 8

int main(void)
{
    puts("=== Mad Libs ===");
    puts("Fill in the blanks!");

    char buf[0x100];
    for (int i = 0; i < ROUNDS; i++)
    {
        printf("(%d) > ", i + 1);
        if (!fgets(buf, sizeof(buf), stdin))
            break;
        printf(buf);
    }

    puts("Story complete!");
    return 0;
}

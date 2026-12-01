#include <stdio.h>
#include <string.h>
#include "game.h"
#include "net.h"

/* Reads one line into buf.
 * Returns 1 if the line fits, 0 if it was too long (the rest is thrown away),
 * -1 if input ended (EOF). */
static int read_line(char *buf, int size)
{
    int ch;

    if (fgets(buf, size, stdin) == NULL)
        return -1;
    if (strchr(buf, '\n') != NULL || feof(stdin))
        return 1;
    while ((ch = getchar()) != '\n' && ch != EOF)   /* throw away the rest */
        ;
    return 0;
}

/* Shows a menu and returns the number chosen (1..count), or -1 if input ended. */
static int ask_choice(const char *title, const char *options[], int count)
{
    char line[16];
    int i, status;

    for (;;) {
        printf("\n%s\n", title);
        for (i = 0; i < count; i++)
            printf("  %d) %s\n", i + 1, options[i]);
        printf("Your choice: ");
        fflush(stdout);

        status = read_line(line, sizeof line);
        if (status == -1)
            return -1;
        if (status == 1 && line[0] >= '1' && line[0] < '1' + count &&
            (line[1] == '\n' || line[1] == '\0'))
            return line[0] - '0';
        printf("Please type a number from 1 to %d.\n", count);
    }
}

/* Network mode: host or join, then play. Returns like game_run(). */
static int play_network(void)
{
    const char *roles[] = { "Host a game (you are A and play first)",
                            "Join a game (you are B)" };
    char ip[64];
    int role, fd, status;

    role = ask_choice("Network game:", roles, 2);
    if (role == -1)
        return -1;

    if (role == 1) {
        fd = net_host();
        if (fd < 0) {
            printf("Could not open port %d.\n", NET_PORT);
            return 0;
        }
        return game_run_network(fd, 'A');
    }

    for (;;) {
        printf("Enter the host's IP address (e.g. 192.168.56.10): ");
        fflush(stdout);
        status = read_line(ip, sizeof ip);
        if (status == -1)
            return -1;
        ip[strcspn(ip, "\n")] = '\0';
        if (status == 1 && ip[0] != '\0')
            break;
    }
    fd = net_join(ip);
    if (fd < 0) {
        printf("Could not connect to %s on port %d.\n", ip, NET_PORT);
        return 0;
    }
    return game_run_network(fd, 'B');
}

int main(void)
{
    const char *modes[] = { "Two players", "Play against the bot",
                            "Play over the network" };
    char line[16];
    int mode, result;

    printf("=== Dots and Boxes ===\n");
    printf("Two players (A and B) take turns joining two neighbouring dots.\n");
    printf("Complete a box to claim it and play again. Most boxes wins.\n");

    for (;;) {
        mode = ask_choice("Choose a mode:", modes, 3);
        if (mode == -1)
            return 0;                   /* input closed: exit cleanly */

        if (mode == 3)
            result = play_network();
        else
            result = game_run(mode - 1);   /* 0 = two players, 1 = bot */
        if (result == -1)
            return 0;

        printf("\nPlay again? (y/n): ");
        fflush(stdout);
        if (read_line(line, sizeof line) == -1)
            return 0;
        if (line[0] != 'y' && line[0] != 'Y')
            break;
    }

    printf("Thanks for playing!\n");
    return 0;
}

// main.c — B+ Tree CLI (test-friendly)
#include "bpt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>   // isatty, fileno

static void usage(const char *prog) {
    fprintf(stderr, "Usage: %s [--order N]\n", prog);
}

static void help(void) {
    printf("Commands:\n");
    printf("  insert <int_key> <string_value>\n");
    printf("  search <int_key>\n");
    printf("  print\n");
    printf("  help\n");
    printf("  exit\n");
}

int main(int argc, char **argv) {
    int order = 4;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--order") == 0) {
            if (i + 1 >= argc) { usage(argv[0]); return 1; }
            order = atoi(argv[++i]);
            if (order < 3) order = 3;
        } else {
            usage(argv[0]);
            return 1;
        }
    }

    BPTree *tree = bpt_create(order);
    if (!tree) {
        fprintf(stderr, "Failed to create tree\n");
        return 2;
    }

    printf("B+ Tree CLI (order=%d). Type 'help' for commands.\n", order);

    int interactive = isatty(fileno(stdin));  // prompt only if a real terminal
    char line[4096];

    while (1) {
        if (interactive) {
            printf("> ");
            fflush(stdout);
        }
        if (!fgets(line, sizeof(line), stdin)) break;

        // strip trailing newline(s)
        size_t len = strlen(line);
        if (len && (line[len-1] == '\n' || line[len-1] == '\r')) line[len-1] = 0;
        if (len > 1 && line[len-2] == '\r') line[len-2] = 0;

        // ignore blank and comment lines (useful in scripted tests)
        if (line[0] == 0) continue;
        if (line[0] == '#') continue;

        if (strncmp(line, "exit", 4) == 0) {
            printf("Bye!\n");
            break;
        } else if (strncmp(line, "help", 4) == 0) {
            help();
        } else if (strncmp(line, "print", 5) == 0) {
            bpt_print(tree);
        } else if (strncmp(line, "insert ", 7) == 0) {
            int key; char val[2048];
            if (sscanf(line + 7, "%d %2047[^\n]", &key, val) == 2) {
                printf(bpt_insert(tree, key, val) == 0 ? "OK\n" : "ERR\n");
            } else {
                printf("usage: insert <int_key> <string_value>\n");
            }
        } else if (strncmp(line, "search ", 7) == 0) {
            int key;
            if (sscanf(line + 7, "%d", &key) == 1) {
                char *res = bpt_search(tree, key);
                if (res) { printf("%d => %s\n", key, res); free(res); }
                else      printf("NOTFOUND\n");
            } else {
                printf("usage: search <int_key>\n");
            }
        } else {
            printf("Unknown command. Type 'help'.\n");
        }
    }

    bpt_destroy(tree);
    return 0;
}

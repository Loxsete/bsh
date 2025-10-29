// main.c
#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <limits.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <pwd.h>
#include <sys/stat.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#define LINEBUF 8192
#define ARGV_MAX 256
#define ALIAS_MAX 64

typedef struct {
    char *name;
    char *value;
} Alias;

static Alias aliases[ALIAS_MAX];
static int alias_count = 0;
static char last_dir[PATH_MAX] = "";
static char history[100][LINEBUF];
static int hist_count = 0;
static int hist_pos = 0;

static int run_builtin(char **argv);
static void expand_aliases(char **argv, int *argc);
static void add_history(const char *line);
static int parse_line(char *line, char **argv, int *bg);
static int handle_redirection(char **argv, int *in_fd, int *out_fd);
static void expand_wildcards(char **argv, int *argc);  
static void trim(char *s);

int main(void) {
    signal(SIGINT, SIG_IGN);
    signal(SIGQUIT, SIG_IGN);
    signal(SIGTSTP, SIG_IGN);
    signal(SIGTTIN, SIG_IGN);
    signal(SIGTTOU, SIG_IGN);

    if (!getenv("PATH")) setenv("PATH", "/bin:/usr/bin:/usr/local/bin", 1);
    if (!getenv("HOME")) {
        struct passwd *pw = getpwuid(getuid());
        setenv("HOME", pw ? pw->pw_dir : "/", 1);
    }

    char *line = NULL;
    size_t linecap = 0;

    while (1) {
        if (isatty(STDIN_FILENO)) {
            char cwd[PATH_MAX];
            char prompt[PATH_MAX + 32];
            const char *user = getenv("USER");
            if (!user) user = getlogin();
            if (!user) user = "user";

            if (getcwd(cwd, sizeof(cwd))) {
                char *home = getenv("HOME");
                if (home && strncmp(cwd, home, strlen(home)) == 0) {
                    snprintf(prompt, sizeof(prompt), "[%s@bsh ~%s]%s ", 
                             user, cwd + strlen(home), geteuid() ? "$" : "#");
                } else {
                    snprintf(prompt, sizeof(prompt), "[%s@bsh %s]%s ", 
                             user, cwd, geteuid() ? "$" : "#");
                }
            } else {
                snprintf(prompt, sizeof(prompt), "[%s@bsh ?]%s ", user, geteuid() ? "$" : "#");
            }
            printf("%s", prompt);
            fflush(stdout);
        }

        ssize_t linelen = getline(&line, &linecap, stdin);
        if (linelen <= 0) {
            if (feof(stdin)) { putchar('\n'); break; }
            continue;
        }

        line[linelen - 1] = '\0';
        trim(line);
        if (!*line) continue;

        add_history(line);

        char *cmd = strdup(line);
        if (!cmd) continue;

        char *argv[ARGV_MAX] = {0};
        int argc = 0;
        int bg = 0;

        if (!parse_line(cmd, argv, &bg)) {
            free(cmd);
            continue;
        }

        if (!argv[0]) {
            free(cmd);
            continue;
        }

        expand_aliases(argv, &argc);
        expand_wildcards(argv, &argc); 

        if (run_builtin(argv)) {
            free(cmd);
            continue;
        }

        int in_fd = STDIN_FILENO, out_fd = STDOUT_FILENO;
        if (!handle_redirection(argv, &in_fd, &out_fd)) {
            free(cmd);
            continue;
        }

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            free(cmd);
            continue;
        }

        if (pid == 0) {
            signal(SIGINT, SIG_DFL);
            signal(SIGQUIT, SIG_DFL);
            signal(SIGTSTP, SIG_DFL);

            if (in_fd != STDIN_FILENO) { dup2(in_fd, STDIN_FILENO); close(in_fd); }
            if (out_fd != STDOUT_FILENO) { dup2(out_fd, STDOUT_FILENO); close(out_fd); }

            if (bg) {
                setsid();
                if (in_fd == STDIN_FILENO) open("/dev/null", O_RDONLY);
            }

            char pathbuf[PATH_MAX];
            snprintf(pathbuf, sizeof(pathbuf), "./cmds/%s", argv[0]);
            execv(pathbuf, argv);
            execvp(argv[0], argv);

            fprintf(stderr, "%s: command not found\n", argv[0]);
            _exit(127);
        }

        free(cmd);

        if (in_fd != STDIN_FILENO) close(in_fd);
        if (out_fd != STDOUT_FILENO) close(out_fd);

        if (!bg) {
            int status;
            waitpid(pid, &status, 0);
        } else {
            printf("[%d] %d\n", ++hist_pos, pid);
        }
    }

    free(line);
    return 0;
}

static void trim(char *s) {
    char *start = s;
    while (*start && (*start == ' ' || *start == '\t')) start++;
    memmove(s, start, strlen(start) + 1);

    char *end = s + strlen(s) - 1;
    while (end >= s && (*end == ' ' || *end == '\t')) *end-- = '\0';
}

static void add_history(const char *line) {
    if (hist_count < 100) {
        strcpy(history[hist_count++], line);
    } else {
        memmove(history, history + 1, 99 * LINEBUF);
        strcpy(history[99], line);
    }
}

static int parse_line(char *line, char **argv, int *bg) {
    *bg = 0;
    char *p = line;
    int argc = 0;

    while (*p) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;

        if (*p == '&' && *(p+1) == '\0') {
            *bg = 1;
            break;
        }

        char *start = p;
        int in_quote = 0;
        while (*p && (in_quote || (*p != ' ' && *p != '\t' && *p != '&'))) {
            if (*p == '"' && *(p-1) != '\\') in_quote = !in_quote;
            p++;
        }

        if (*p) *p++ = '\0';

        if (argc < ARGV_MAX - 1) {
            argv[argc++] = start;
        }
    }

    argv[argc] = NULL;
    return argc > 0;
}

static void expand_aliases(char **argv, int *argc) {
    for (int i = 0; i < alias_count; i++) {
        if (strcmp(argv[0], aliases[i].name) == 0) {
            char *val = strdup(aliases[i].value);
            if (!val) return;

            char *tok = strtok(val, " \t");
            int new_argc = 0;
            char *new_argv[ARGV_MAX];

            while (tok && new_argc < ARGV_MAX - *argc - 1) {
                new_argv[new_argc++] = tok;
                tok = strtok(NULL, " \t");
            }

            for (int j = 1; j < *argc; j++) {
                new_argv[new_argc++] = argv[j];
            }

            memcpy(argv, new_argv, new_argc * sizeof(char*));
            argv[new_argc] = NULL;
            *argc = new_argc;
            free(val);
            return;
        }
    }
}

static void expand_wildcards(char **argv, int *argc) {
    char **new_argv = calloc(ARGV_MAX, sizeof(char*));
    int new_argc = 0;

    for (int i = 0; i < *argc; i++) {
        glob_t gl;
        if (glob(argv[i], GLOB_NOCHECK, NULL, &gl) == 0) {
            for (size_t j = 0; j < gl.gl_pathc && new_argc < ARGV_MAX - 1; j++) {
                new_argv[new_argc++] = strdup(gl.gl_pathv[j]);
            }
            globfree(&gl);
        }
    }

    *argc = new_argc;
    memcpy(argv, new_argv, new_argc * sizeof(char*));
    free(new_argv);
}

static int handle_redirection(char **argv, int *in_fd, int *out_fd) {
    *in_fd = STDIN_FILENO;
    *out_fd = STDOUT_FILENO;

    for (int i = 0; argv[i]; i++) {
        if (strcmp(argv[i], "<") == 0 && argv[i+1]) {
            *in_fd = open(argv[i+1], O_RDONLY);
            if (*in_fd < 0) { perror(argv[i+1]); return 0; }
            memmove(&argv[i], &argv[i+2], (ARGV_MAX - i - 1) * sizeof(char*));
            i--;
        } else if (strcmp(argv[i], ">") == 0 && argv[i+1]) {
            *out_fd = open(argv[i+1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (*out_fd < 0) { perror(argv[i+1]); return 0; }
            memmove(&argv[i], &argv[i+2], (ARGV_MAX - i - 1) * sizeof(char*));
            i--;
        } else if (strcmp(argv[i], ">>") == 0 && argv[i+1]) {
            *out_fd = open(argv[i+1], O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (*out_fd < 0) { perror(argv[i+1]); return 0; }
            memmove(&argv[i], &argv[i+2], (ARGV_MAX - i - 1) * sizeof(char*));
            i--;
        }
    }
    return 1;
}

static int run_builtin(char **args) {
    if (!args[0]) return 1;

    if (strcmp(args[0], "cd") == 0) {
        char *dir = args[1];
        if (!dir || strcmp(dir, "~") == 0) dir = getenv("HOME");
        else if (strcmp(dir, "-") == 0) dir = last_dir[0] ? last_dir : getenv("HOME");
        if (!dir) dir = "/";

        char cwd[PATH_MAX];
        if (getcwd(cwd, sizeof(cwd))) strcpy(last_dir, cwd);
        if (chdir(dir) != 0) perror("cd");
        return 1;
    }

    if (strcmp(args[0], "exit") == 0) {
        exit(args[1] ? atoi(args[1]) : 0);
    }

    if (strcmp(args[0], "alias") == 0) {
        if (!args[1]) {
            for (int i = 0; i < alias_count; i++) {
                printf("alias %s='%s'\n", aliases[i].name, aliases[i].value);
            }
        } else if (strchr(args[1], '=')) {
            char *name = args[1];
            char *value = strchr(name, '=');
            *value++ = '\0';
            if (alias_count < ALIAS_MAX) {
                aliases[alias_count].name = strdup(name);
                aliases[alias_count].value = strdup(value);
                alias_count++;
            }
        }
        return 1;
    }

    if (strcmp(args[0], "unalias") == 0 && args[1]) {
        for (int i = 0; i < alias_count; i++) {
            if (strcmp(aliases[i].name, args[1]) == 0) {
                free(aliases[i].name);
                free(aliases[i].value);
                memmove(&aliases[i], &aliases[i+1], (alias_count - i - 1) * sizeof(Alias));
                alias_count--;
                break;
            }
        }
        return 1;
    }

    if (strcmp(args[0], "history") == 0) {
        for (int i = 0; i < hist_count; i++) {
            printf("%4d  %s\n", i + 1, history[i]);
        }
        return 1;
    }

    if (strcmp(args[0], "export") == 0 && args[1]) {
        char *eq = strchr(args[1], '=');
        if (eq) {
            *eq = '\0';
            setenv(args[1], eq + 1, 1);
        } else {
            char *val = getenv(args[1]);
            if (val) printf("%s=%s\n", args[1], val);
        }
        return 1;
    }

    if (strcmp(args[0], "unset") == 0 && args[1]) {
        unsetenv(args[1]);
        return 1;
    }

    return 0;
}

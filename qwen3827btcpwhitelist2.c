// gcc qwen3827btcpwhitelist2.c -o qwen3827btcpwhitelist2.bin -O3 -Wall -Wextra -mssse3

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <fcntl.h>
#include <errno.h>
#include <libgen.h>
#include <signal.h>

#define PORT            8181
#define BUFFER_SIZE     4096
#define MAX_CMD         1024
#define MAX_SEGMENTS    1024
#define WHITELIST_FILE  "tcpwhitelist.txt"

static void xwrite(int fd, const char *buf, size_t len)
{
    ssize_t ret = write(fd, buf, len);
    (void)ret;
}

/* ------------------------------------------------------------------ */
static int is_permitted(const char *command)
{
    char cmd_copy_buff[MAX_CMD];
    char *cmd_copy = cmd_copy_buff;
    strncpy(cmd_copy, command, sizeof(cmd_copy_buff) - 1);
    cmd_copy[sizeof(cmd_copy_buff) - 1] = '\0';

    /* Trim leading whitespace */
    while (*cmd_copy == ' ' || *cmd_copy == '\t')
        cmd_copy++;

    char *end = cmd_copy;
    while (*end && *end != ' ' && *end != '\t')
        end++;
    *end = '\0';

    if (*cmd_copy == '\0')
        return 0;

    char *prog = cmd_copy;
    char *base = basename(prog);

    FILE *fp = fopen(WHITELIST_FILE, "r");
    if (!fp)
        return 0;

    char line[MAX_CMD];
    int found = 0;
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') continue;
        if (strcmp(line, prog) == 0 || strcmp(line, base) == 0) {
            found = 1;
            break;
        }
    }
    fclose(fp);
    return found;
}

/* ------------------------------------------------------------------ */
/* Forbidden characters for an INDIVIDUAL segment.
   '&' is forbidden here (single ampersand = background),
   but '&&' has already been used as a separator and removed.          */
static int contains_forbidden(const char *cmd)
{
    for (const char *p = cmd; *p; p++) {
        switch (*p) {
        case ';': case '|': case '&': case '$':
        case '`': case '(': case ')': case '!':
        case '*': case '?':
        case '[': case ']':
            return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Split a command string on "&&" (the two-character sequence).
   Returns the number of segments.  Modifies cmd in-place.             */
static int split_and_validate(char *cmd, char **segments, int 
max_segments)
{
    int count = 0;
    char *start = cmd;

    while (count < max_segments) {
        char *p = strstr(start, "&&");
        if (p) {
            *p = '\0';
            start = p + 2;
        }
        segments[count++] = start;
        if (!p) break;
    }

    /* Validate each segment */
    for (int i = 0; i < count; i++) {
        char *s = segments[i];
        while (*s == ' ' || *s == '\t') s++;

        if (*s == '\0')
            return -1;

        if (contains_forbidden(s))
            return -1;

        if (!is_permitted(s))
            return -1;
    }

    return count;
}

/* ------------------------------------------------------------------ */
int main(void)
{
    int server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);

    signal(SIGPIPE, SIG_IGN);

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) { perror("socket"); return 1; }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family      = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port        = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0) {
        perror("bind"); close(server_fd); return 1;
    }
    if (listen(server_fd, 5) < 0) {
        perror("listen"); close(server_fd); return 1;
    }
    fprintf(stderr, "tcpwhitelist server listening on port %d\n", PORT);

    while (1) {
        client_fd = accept(server_fd, (struct sockaddr *)&client_addr,
                           &client_len);
        if (client_fd < 0) {
            if (errno == EINTR) continue;
            perror("accept");
            continue;
        }

        /* ---- read one line ---- */
        char buffer[BUFFER_SIZE] = {0};
        char *pos = buffer;
        int n;
        while (pos - buffer < (int)(BUFFER_SIZE - 1)) {
            n = (int)read(client_fd, pos, 1);
            if (n <= 0) break;
            if (*pos == '\n' || *pos == '\r') { *pos = '\0'; break; }
            pos++;
        }
        *pos = '\0';

        if (buffer[0] == '\0') { close(client_fd); continue; }

        /* ---- validate on a COPY so the original buffer is preserved 
---- */
        {
            char copy[BUFFER_SIZE];
            strncpy(copy, buffer, sizeof(copy) - 1);
            copy[sizeof(copy) - 1] = '\0';

            char *vsegs[MAX_SEGMENTS];
            int vnseg = split_and_validate(copy, vsegs, MAX_SEGMENTS);

            if (vnseg < 0) {
                xwrite(client_fd, "DENIED: validation failed\n", 27);
                close(client_fd);
                continue;
            }
        }
        /* buffer is still the original, unmodified command string */

        /* ---- fork / exec ---- */
        int pipefd[2];
        if (pipe(pipefd) < 0) {
            perror("pipe");
            close(client_fd);
            continue;
        }

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            close(pipefd[0]); close(pipefd[1]);
            close(client_fd);
            continue;
        }

        if (pid == 0) {
            /* ===== child ===== */
            close(pipefd[0]);

            dup2(pipefd[1], STDOUT_FILENO);
            close(pipefd[1]);

            int dn = open("/dev/null", O_RDONLY);
            if (dn >= 0) { dup2(dn, STDIN_FILENO); close(dn); }

            dn = open("/dev/null", O_WRONLY);
            if (dn >= 0) { dup2(dn, STDERR_FILENO); close(dn); }

            execl("/bin/sh", "sh", "-c", buffer, (char *)NULL);
            _exit(127);
        }

        /* ===== parent ===== */
        close(pipefd[1]);

        char outbuf[BUFFER_SIZE];
        ssize_t bytes;
        while ((bytes = read(pipefd[0], outbuf, sizeof(outbuf))) > 0) {
            ssize_t w = 0;
            while (w < bytes) {
                ssize_t r = write(client_fd, outbuf + w,
                                 (size_t)(bytes - w));
                if (r <= 0) break;
                w += r;
            }
        }
        close(pipefd[0]);

        int status;
        waitpid(pid, &status, 0);

        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
            xwrite(client_fd, "OK\n", 3);
        } else {
            xwrite(client_fd, "FAILED\n", 7);
        }

        close(client_fd);
    }

    close(server_fd);
    return 0;
}


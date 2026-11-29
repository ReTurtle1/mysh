#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>

void reap(int sig)
{
    (void)sig;

    while (waitpid(-1, NULL, WNOHANG) > 0)
        ;
}

int main()
{
    char line[1024];
    char *av[64];

    signal(SIGCHLD, reap);

    while (1) {
        printf("mysh> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            printf("\n");
            break;
        }

        char *p = strchr(line, '\n');
        if (p != NULL)
            *p = '\0';

        int n = 0;
        char *s = strtok(line, " ");

        while (s != NULL && n < 63) {
            av[n] = s;
            n++;
            s = strtok(NULL, " ");
        }

        av[n] = NULL;

        if (n == 0)
            continue;

        if (strcmp(av[0], "exit") == 0)
            break;

        if (strcmp(av[0], "cd") == 0) {
            char *where = av[1];

            if (where == NULL)
                where = getenv("HOME");

            if (chdir(where) != 0)
                perror("cd");

            continue;
        }

        int bg = 0;

        if (n > 0 && strcmp(av[n - 1], "&") == 0) {
            bg = 1;
            av[n - 1] = NULL;
            n--;
        }

        /*
         * Look for a pipe first.
         */
        int numpipes = 0;

        for (int i = 0; i < n; i++) {
            if (strcmp(av[i], "|") == 0)
                numpipes++;
        }

        if (numpipes != 0) {
            char **cmds[64];
            int numcmds = 0;

            cmds[numcmds++] = av;

            for (int i = 0; i < n; i++) {
                if (strcmp(av[i], "|") == 0) {
                    av[i] = NULL;

                    if (i + 1 < n)
                        cmds[numcmds++] = &av[i + 1];
                }
            }

            int pp[63][2];

            for (int i = 0; i < numcmds - 1; i++) {
                if (pipe(pp[i]) < 0) {
                    perror("pipe");
                    return 1;
                }
            }

            pid_t kids[64];

            for (int i = 0; i < numcmds; i++) {
                kids[i] = fork();

                if (kids[i] < 0) {
                    perror("fork");
                    return 1;
                }

                if (kids[i] == 0) {
                    if (i != 0)
                        dup2(pp[i - 1][0], STDIN_FILENO);

                    if (i != numcmds - 1)
                        dup2(pp[i][1], STDOUT_FILENO);

                    for (int j = 0; j < numcmds - 1; j++) {
                        close(pp[j][0]);
                        close(pp[j][1]);
                    }

                    execvp(cmds[i][0], cmds[i]);

                    perror("exec");
                    exit(1);
                }
            }

            for (int i = 0; i < numcmds - 1; i++) {
                close(pp[i][0]);
                close(pp[i][1]);
            }

            if (!bg) {
                for (int i = 0; i < numcmds; i++)
                    waitpid(kids[i], NULL, 0);
            }

            continue;
        }

        char *infile = NULL;
        char *outfile = NULL;

        for (int i = 0; i < n; i++) {
            if (av[i] == NULL)
                continue;

            if (strcmp(av[i], "<") == 0) {
                if (i + 1 < n) {
                    infile = av[i + 1];
                    av[i] = NULL;
                }
            }
            else if (strcmp(av[i], ">") == 0) {
                if (i + 1 < n) {
                    outfile = av[i + 1];
                    av[i] = NULL;
                }
            }
        }

        pid_t child = fork();

        if (child < 0) {
            perror("fork");
            continue;
        }

        if (child == 0) {
            if (infile != NULL) {
                int fd = open(infile, O_RDONLY);

                if (fd < 0) {
                    perror("open");
                    exit(1);
                }

                dup2(fd, STDIN_FILENO);
                close(fd);
            }

            if (outfile != NULL) {
                int fd = open(outfile,
                              O_WRONLY | O_CREAT | O_TRUNC,
                              0644);

                if (fd < 0) {
                    perror("open");
                    exit(1);
                }

                dup2(fd, STDOUT_FILENO);
                close(fd);
            }

            execvp(av[0], av);

            perror("exec");
            exit(1);
        }

        if (!bg)
            waitpid(child, NULL, 0);
    }

    return 0;
}
